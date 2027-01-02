#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Application/Script/JIT.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>

#if !defined(_M_X64) && !defined(__x86_64__)
#error FlintScript JIT requires Windows x64
#endif

namespace FlintEngine::Script
{
    namespace
    {
        // Windows x64 leaf ABI: RCX = frame, EDX = budget, R8 = inputs, R9 = outputs.
        // Only volatile registers are used. Native code never calls out or modifies RSP.
        constexpr ui4 SLOT_COUNT = 2048;
        struct Frame
        {
            ui4 budget = INSTRUCTION_LIMIT;
            sf4 slots[SLOT_COUNT];
            const ui1* keys;
        };
        struct Resume
        {
            Operator code;
            UTF8String name;
            ui4 src, second;
            ui4 dst;
            size offset;
        };
        struct Fixup
        {
            size displacement;
            size target;
        };
        class Encoder
        {
        public:
            FlintEngine::List<ui1> bytes;
            FlintEngine::List<Resume> math;
            size Here() const
            {
                return bytes.size();
            }
            void Emit(FlintStd::initializer_list<ui1> data)
            {
                bytes.insert(bytes.end(), data);
            }
            void Word(ui4 value)
            {
                auto _data = FlintStd::bit_cast<FlintEngine::Array<ui1, 4>>(value);
                bytes.insert(bytes.end(), _data.begin(), _data.end());
            }
            void Patch(size location, size target)
            {
                const auto _delta = static_cast<si4>(target) - static_cast<si4>(location + 4);
                FlintStd::memcpy(bytes.data() + location, &_delta, 4);
            }
            size Jump(ui1 condition = 0)
            {
                if (condition)
                {
                    Emit({ 0x0f, condition });
                }
                else
                {
                    Emit({ 0xe9 });
                }
                const auto _location = Here();
                Word(0);
                return _location;
            }
            void Exit(ui4 status)
            {
                Emit({ 0xb8 });
                Word(status);
                Emit({ 0xc3 });
            }
            void Immediate(ui4 bits, ui1 dst = 0)
            {
                Emit({ 0xb8 });
                Word(bits);
                Emit({ 0x66, 0x0f, 0x6e, static_cast<ui1>(0xc0 | (dst << 3)) }); // movd xmm,eax
            }
            void Memory(ui1 opcode, ui1 xmm, ui4 slot)
            {
                Emit({ 0xf3, 0x0f, opcode, static_cast<ui1>(0x81 | (xmm << 3)) });
                Word(4 + slot * 4);
            }
            void Reg(ui1 opcode, ui1 dst, ui1 src)
            {
                if (opcode == 0x10)
                {
                    Emit({ 0x0f, 0x28, static_cast<ui1>(0xc0 | (dst << 3) | src) });
                    return;
                }
                Emit({ 0xf3, 0x0f, opcode, static_cast<ui1>(0xc0 | (dst << 3) | src) });
            }
        };
    }

    class JITCompiler
    {
    public:
        Encoder Compile(const Function& source)
        {
            Assign(source);
            Generate(source, 0, 0, 1);
            m_code.Exit(0);
            const auto _error = m_code.Here();
            m_code.Exit(1);
            for (auto _location : m_checks)
            {
                m_code.Patch(_location, _error);
            }
            if (!m_invalid.empty())
            {
                for (auto _location : m_invalid)
                {
                    m_code.Patch(_location, m_code.Here());
                }
                m_code.Exit(0xffffffffu);
            }
            return FlintStd::move(m_code);
        }

    private:
        Encoder m_code;
        FlintEngine::List<size> m_checks, m_invalid;
        FlintEngine::Array<ui1, SLOT_COUNT> m_xmm = decltype(m_xmm)::Filled(0);
        size m_expanded = 0;
        void Assign(const Function& source)
        {
            // Keep the most frequently read operands in XMM1..4. XMM0 and XMM5 are scratch.
            FlintEngine::Array<ui4, 256> _scores{};
            for (const auto& _i : source.m_body)
            {
                if (_i.code >= Operator::Add && _i.code <= Operator::Div)
                {
                    _scores[_i.dst] += 3;
                }
                if (_i.code != Operator::Literal && _i.code != Operator::Jump)
                {
                    ++_scores[_i.a];
                }
                if ((_i.code >= Operator::Add && _i.code <= Operator::Div) || _i.code == Operator::BranchLessFalse || _i.code == Operator::Less ||
                    _i.code == Operator::Equal)
                {
                    ++_scores[_i.b];
                }
            }
            for (ui1 i = 1; i <= 4; ++i)
            {
                auto _best = FlintStd::max_element(_scores.begin(), _scores.end());
                if (!*_best)
                {
                    break;
                }
                m_xmm[_best - _scores.begin()] = i;
                *_best = 0;
            }
        }
        void Load(ui4 slot, ui1 dst = 0)
        {
            if (m_xmm[slot])
            {
                m_code.Reg(0x10, dst, m_xmm[slot]);
            }
            else
            {
                m_code.Memory(0x10, dst, slot);
            }
        }
        void Store(ui4 slot)
        {
            if (m_xmm[slot])
            {
                m_code.Reg(0x10, m_xmm[slot], 0);
            }
            else
            {
                m_code.Memory(0x11, 0, slot);
            }
        }
        void Binary(ui1 opcode, ui4 rhs)
        {
            if (m_xmm[rhs])
            {
                m_code.Reg(opcode, 0, m_xmm[rhs]);
            }
            else
            {
                m_code.Memory(opcode, 0, rhs);
            }
        }
        void Math(Operator code, ui4 src, ui4 second, ui4 dst, UTF8String name = {})
        {
            // Yield to the host for libm, then resume with the same frame and instruction budget.
            for (ui4 i = 0; i < 256; ++i)
            {
                if (m_xmm[i])
                {
                    m_code.Memory(0x11, m_xmm[i], i);
                }
            }
            m_code.Emit({ 0x89, 0x11 });
            m_code.Exit(static_cast<ui4>(m_code.math.size() + 2));
            m_code.math.push_back({ code, FlintStd::move(name), src, second, dst, m_code.Here() });
            for (ui4 i = 0; i < 256; ++i)
            {
                if (m_xmm[i])
                {
                    m_code.Memory(0x10, m_xmm[i], i);
                }
            }
        }
        static ui1 Arithmetic(Operator code)
        {
            constexpr ui1 OPCODES[] = { 0x58, 0x5c, 0x59, 0x5e };
            return OPCODES[static_cast<ui1>(code) - static_cast<ui1>(Operator::Add)];
        }

        // A straight chain of arithmetic with constants can stay entirely in XMM0.
        bool TryChain(const Function& fn)
        {
            if (fn.m_body.size() > 64)
            {
                return false;
            }
            FlintEngine::Array<bool, 256> _known{};
            FlintEngine::Array<ui4, 256> _bits{};
            ui1 _current = 0;
            for (const auto& _i : fn.m_body)
            {
                if (_i.code == Operator::Literal && _i.dst != _current)
                {
                    _known[_i.dst] = true;
                    _bits[_i.dst] = _i.data;
                }
                else if (_i.code >= Operator::Add && _i.code <= Operator::Div && _i.a == _current && _known[_i.b])
                {
                    _current = _i.dst;
                    _known[_current] = false;
                }
                else if (_i.code != Operator::Return || &_i != &fn.m_body.back() || _i.a != _current)
                {
                    return false;
                }
            }
            m_code.Emit({ 0x81, 0xea });
            m_code.Word(static_cast<ui4>(fn.m_body.size()));
            m_checks.push_back(m_code.Jump(0x82));
            for (const auto& _i : fn.m_body)
            {
                if (_i.code == Operator::Literal)
                {
                    _bits[_i.dst] = _i.data;
                }
                else if (_i.code != Operator::Return)
                {
                    m_code.Immediate(_bits[_i.b], 5);
                    m_code.Reg(Arithmetic(_i.code), 0, 5);
                }
            }
            return true;
        }

        void Compare(ui4 lhs, ui4 rhs)
        {
            ui1 _left = m_xmm[lhs];
            if (!_left)
            {
                Load(lhs);
            }
            if (m_xmm[rhs])
            {
                m_code.Emit({ 0x0f, 0x2e, static_cast<ui1>(0xc0 | (_left << 3) | m_xmm[rhs]) });
            }
            else
            {
                m_code.Emit({ 0x0f, 0x2e, static_cast<ui1>(0x81 | (_left << 3)) });
                m_code.Word(4 + rhs * 4);
            }
        }

        // Move the common cost of a single-entry if/else to its join. Only the longer
        // arm pays the difference, so both paths still count exactly the VM instructions.
        static FlintEngine::List<si4> FoldCosts(const FlintEngine::List<Instruction>& body, const FlintEngine::List<bool>& starts)
        {
            auto _adjust = FlintEngine::List<si4>::WithSize(body.size());
            auto _incoming = FlintEngine::List<ui4>::WithSize(body.size());
            for (const auto& _instruction : body)
            {
                if (_instruction.code == Operator::Jump || _instruction.code == Operator::Branch || _instruction.code == Operator::BranchLessFalse)
                {
                    ++_incoming[_instruction.data];
                }
            }
            for (size i = 0; i < body.size(); ++i)
            {
                const auto& _test = body[i];
                if (_test.code != Operator::BranchLessFalse && _test.code != Operator::Branch)
                {
                    continue;
                }
                const size _left = i + 1;
                const size _right = _test.data;
                if (_right <= _left || body[_right - 1].code != Operator::Jump)
                {
                    continue;
                }
                const size _join = body[_right - 1].data;
                if (_join <= _right || _incoming[_left] || _incoming[_right] != 1 || _incoming[_join] != 1)
                {
                    continue;
                }
                bool _simple = true;
                for (size j = _left; j < _join; ++j)
                {
                    if ((j != _left && j != _right && starts[j]) || (j != _right - 1 && body[j].code >= Operator::Branch))
                    {
                        _simple = false;
                        break;
                    }
                }
                if (!_simple)
                {
                    continue;
                }
                const auto _common = static_cast<si4>(FlintStd::min(_right - _left, _join - _right));
                --_adjust[i];
                _adjust[_right - 1] -= _common;
                _adjust[_join - 1] -= _common;
                _adjust[_join] += _common + 1;
                i = _join - 1;
            }
            return _adjust;
        }

        void Generate(const Function& fn, ui4 base, ui4 result, ui4 depth)
        {
            const auto& _body = fn.m_body;
            m_expanded += _body.size();
            if (depth > 64 || m_expanded > 8192)
            {
                throw FlintStd::runtime_error("JIT expansion limit");
            }
            ui4 _width = 1;
            auto _starts = FlintEngine::List<bool>::WithSize(_body.size() + 1);
            _starts.back() = true;
            for (size i = 0; i < _body.size(); ++i)
            {
                const auto& _instruction = _body[i];
                for (auto _r : { _instruction.a, _instruction.b, _instruction.dst })
                {
                    _width = FlintStd::max(_width, static_cast<ui4>(_r) + 1);
                }
                if (_instruction.code == Operator::Jump || _instruction.code == Operator::Branch || _instruction.code == Operator::BranchLessFalse)
                {
                    _starts[_instruction.data] = true;
                    _starts[i + 1] = true;
                }
                if (_instruction.code == Operator::Return || _instruction.code == Operator::Call)
                {
                    _starts[i + 1] = true;
                }
            }
            if (base + _width > SLOT_COUNT)
            {
                throw FlintStd::runtime_error("JIT frame limit");
            }
            if (!base)
            {
                m_code.Memory(0x10, 0, 0);
            }
            Store(base);
            m_code.Emit({ 0x0f, 0x57, 0xc0 }); // xorps xmm0,xmm0
            for (ui4 i = 1; i < _width; ++i)
            {
                Store(base + i);
            }
            const auto _repeatTest = [&](size index)
            {
                const auto& _jump = _body[index];
                return _jump.code == Operator::Jump && _jump.data < index && _body[_jump.data].code == Operator::BranchLessFalse &&
                       _body[_jump.data].data == index + 1;
            };
            const auto _adjust = FoldCosts(_body, _starts);
            auto _labels = FlintEngine::List<size>::WithSize(_body.size() + 1);
            FlintEngine::List<Fixup> _fixups;
            size _end = 0;
            for (size pc = 0; pc < _body.size(); ++pc)
            {
                if (m_code.Here() > 1024 * 1024)
                {
                    throw FlintStd::runtime_error("JIT code size limit");
                }
                _labels[pc] = m_code.Here();
                if (pc == _end)
                {
                    do
                    {
                        ++_end;
                    } while (!_starts[_end]);
                    si4 _cost = _repeatTest(_end - 1) ? 1 : 0;
                    for (size j = pc; j < _end; ++j)
                    {
                        _cost += 1 + _adjust[j];
                    }
                    if (_cost > 0 && _cost <= 127)
                    {
                        m_code.Emit({ 0x83, 0xea, static_cast<ui1>(_cost) });
                    }
                    else if (_cost > 127)
                    {
                        m_code.Emit({ 0x81, 0xea });
                        m_code.Word(_cost);
                    }
                    // Each cycle crosses a backward edge. Check before it, at calls and at exits.
                    const auto& _last = _body[_end - 1];
                    if (_last.code == Operator::Return || _last.code == Operator::Call ||
                        ((_last.code == Operator::Jump || _last.code == Operator::Branch || _last.code == Operator::BranchLessFalse) &&
                         _last.data < _end))
                    {
                        m_checks.push_back(m_code.Jump(0x88));
                    }
                }
                const auto& _i = _body[pc];
                const auto _a = base + _i.a;
                const auto _b = base + _i.b;
                const auto _dst = base + _i.dst;
                switch (_i.code)
                {
                case Operator::LoadInput:
                    m_code.Emit({ 0xf3, 0x41, 0x0f, 0x10, 0x80 }); // movss xmm0, [r8 + offset]
                    m_code.Word(_i.data * 4);
                    break;
                case Operator::StoreOutput:
                    Load(_a);
                    // Reject NaN and infinity before publishing the value.
                    m_code.Emit({ 0x66, 0x0f, 0x7e, 0xc0, 0x25 });
                    m_code.Word(0x7f800000);
                    m_code.Emit({ 0x3d });
                    m_code.Word(0x7f800000);
                    m_invalid.push_back(m_code.Jump(0x84));
                    m_code.Emit({ 0xf3, 0x41, 0x0f, 0x11, 0x81 }); // movss [r9 + offset], xmm0
                    m_code.Word(_i.data * 4);
                    continue;
                case Operator::LoadKey:
                    m_code.Emit({ 0x48, 0x8b, 0x81 });
                    m_code.Word(offsetof(Frame, keys));
                    m_code.Emit({ 0x80, 0xb8 });
                    m_code.Word(_i.data);
                    m_code.Emit({ 0, 0x0f, 0x95, 0xc0, 0x0f, 0xb6, 0xc0, 0xf3, 0x0f, 0x2a, 0xc0 });
                    break;
                case Operator::Literal:
                    m_code.Immediate(_i.data);
                    break;
                case Operator::Copy:
                    Load(_a);
                    break;
                case Operator::Add:
                case Operator::Sub:
                case Operator::Mul:
                case Operator::Div:
                {
                    if (_dst == _a && m_xmm[_dst])
                    {
                        if (m_xmm[_b])
                        {
                            m_code.Reg(Arithmetic(_i.code), m_xmm[_dst], m_xmm[_b]);
                        }
                        else
                        {
                            m_code.Memory(Arithmetic(_i.code), m_xmm[_dst], _b);
                        }
                        continue;
                    }
                    Load(_a);
                    Binary(Arithmetic(_i.code), _b);
                    break;
                }
                case Operator::Neg:
                    Load(_a, 5);
                    m_code.Immediate(0x80000000u);
                    m_code.Emit({ 0x0f, 0x57, 0xc5 });
                    break;
                case Operator::Less:
                case Operator::Equal:
                    Load(_a);
                    Binary(0xc2, _b);
                    m_code.Emit({ static_cast<ui1>(_i.code == Operator::Less) });
                    m_code.Reg(0x10, 5, 0);
                    m_code.Immediate(0x3f800000);
                    m_code.Emit({ 0x0f, 0x54, 0xc5 });
                    break;
                case Operator::Property:
                case Operator::SetProperty:
                case Operator::Has:
                case Operator::Entity:
                    Math(_i.code, _a, _b, _dst, fn.m_names[_i.data]);
                    continue;
                case Operator::Sin:
                case Operator::Cos:
                case Operator::Read:
                case Operator::Write:
                case Operator::Held:
                case Operator::Mod:
                    Math(_i.code, _a, _b, _dst);
                    continue;
                case Operator::Call:
                    Load(_a);
                    if (depth < 64 && TryChain(*fn.m_calls[_i.data]))
                    {
                        Store(_dst);
                        continue;
                    }
                    Generate(*fn.m_calls[_i.data], base + _width, _dst, depth + 1);
                    continue;
                case Operator::BranchLessFalse:
                    Compare(_b, _a);
                    _fixups.push_back({ m_code.Jump(0x86), _i.data });
                    continue;
                case Operator::Branch:
                    Load(_a);
                    m_code.Emit({ 0x0f, 0x57, 0xed, 0x0f, 0x2e, 0xc5, 0x7a, 0x06 }); // unordered counts as true
                    _fixups.push_back({ m_code.Jump(0x84), _i.data });
                    continue;
                case Operator::Jump:
                    if (_repeatTest(pc))
                    {
                        // Repeat the header test at the tail and fall through on loop exit.
                        const auto& _test = _body[_i.data];
                        Compare(base + _test.b, base + _test.a);
                        _fixups.push_back({ m_code.Jump(0x87), _i.data + 1 });
                        continue;
                    }
                    _fixups.push_back({ m_code.Jump(), _i.data });
                    continue;
                case Operator::Return:
                    Load(_a);
                    if (base)
                    {
                        Store(result);
                    }
                    else
                    {
                        m_code.Memory(0x11, 0, 0);
                    }
                    _fixups.push_back({ m_code.Jump(), _body.size() });
                    continue;
                }
                Store(_dst);
            }
            _labels.back() = m_code.Here();
            for (const auto& _fix : _fixups)
            {
                m_code.Patch(_fix.displacement, _labels[_fix.target]);
            }
        }
    };

    struct JITFunction::Image
    {
        FlintEngine::List<Resume> math;
        ContextSize required;
        ui1* code = nullptr;
        explicit Image(const Function& source)
        {
            required = source.Required();
            auto _native = JITCompiler{}.Compile(source);
            math = FlintStd::move(_native.math);
            const auto _size = _native.bytes.size();
            code = static_cast<ui1*>(VirtualAlloc(nullptr, _size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
            if (!code)
            {
                throw FlintStd::runtime_error("Cannot allocate JIT image");
            }
            FlintStd::memcpy(code, _native.bytes.data(), _size);
            DWORD _old{};
            if (!VirtualProtect(code, _size, PAGE_EXECUTE_READ, &_old) ||
                !FlushInstructionCache(GetCurrentProcess(), code, _size))
            {
                VirtualFree(code, 0, MEM_RELEASE);
                throw FlintStd::runtime_error("Cannot publish JIT image");
            }
        }
        ~Image()
        {
            VirtualFree(code, 0, MEM_RELEASE);
        }
        Image(const Image&) = delete;
        Image& operator = (const Image&) = delete;
    };
    JITFunction::JITFunction(const Function& source)
        : m_image(FlintStd::make_shared<Image>(source))
    {
    }
    sf4 JITFunction::operator () (sf4 argument, Context context) const
    {
        using Entry = ui4 (*)(Frame*, ui4, const sf4*, sf4*);
        m_image->required.Check(context);
        Frame _frame;
        _frame.keys = context.keys.data();
        _frame.slots[0] = argument;
        size _offset = 0;
        while (true)
        {
            const auto _entry = reinterpret_cast<Entry>(m_image->code + _offset);
            const auto _status = _entry(&_frame, _frame.budget, context.inputs.data(), context.outputs.data());
            if (!_status)
            {
                return _frame.slots[0];
            }
            if (_status == 0xffffffffu)
            {
                throw FlintStd::runtime_error("Invalid script output");
            }
            if (_status == 1)
            {
                throw FlintStd::runtime_error("FlintScript instruction limit exceeded");
            }
            const auto& _resume = m_image->math.at(_status - 2);
            const auto _x = _frame.slots[_resume.src];
            const auto _y = _frame.slots[_resume.second];
            _frame.slots[_resume.dst] = !_resume.name.empty()   ? context.Named(_resume.code, _resume.name, _x)
                                        : _resume.code == Operator::Sin ? FlintStd::sin(_x)
                                        : _resume.code == Operator::Cos ? FlintStd::cos(_x)
                                        : _resume.code == Operator::Mod ? FlintStd::fmod(_x, _y)
                                                                : context.Apply(_resume.code, _x, _y);
            _offset = _resume.offset;
        }
    }
}
