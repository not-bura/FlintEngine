---
name: cpp-coding-style
description: Apply the user's C++ style when writing, editing, reviewing, or formatting C++ sources, headers, and tests, including API design, file organization, and build integration. Update the rules when the user gives C++ style feedback.
---

# C++ coding style

## Header and implementation design

- Keep public declarations, data layout, lifetime constraints, and default arguments in the header. Put ordinary function bodies in a matching .cpp that includes its own header first. Keep defaulted/deleted members and trivial accessors inline where useful.
- Definitions required by templates and constant evaluation must remain visible to callers. Use only .h, .cpp, and .hpp for project-owned C++ code. Put separate caller-visible definitions in a matching .hpp included at the end of the .h, or use a self-contained .hpp for template types. Keep implementation-only dependencies in .cpp files. Avoid relying on the include order of one consumer.
- When editing a header, check whether unrelated responsibilities or significant bodies have accumulated. Separate them by responsibility within the current scope. Preserve behavior, public signatures, and platform guards. Keep unrelated user work intact.
- In FlintEngine use ::size from Domain/Type.h for sizes and offsets. Keep allocation policy and traits in Infrastructure/Allocator, element lifetime in Domain/Collections, owned bytes and borrowed views in Domain/UTF8, and native string conversions in Domain/Std.
- In FlintEngine, UTF8Char holds one Unicode scalar value. UTF8String and UTF8StringView use code points for indexing, iteration and Length(). For example, UTF8StringView("あいう")[1] == U'い'. Use UTF8Byte for storage, ByteAt() for byte access and ByteLength() for byte counts. size(), search offsets and substr use bytes. Use Bytes() or c_str() for narrow native APIs.
- Trace every consumer before moving definitions. Register each implementation once per linked program in the owning target, including standalone tools and platform builds. In FlintEngine check the root CMakeLists.txt, cmake modules, android/CMakeLists.txt and tests. Check standalone header compilation and link the affected executables, then run their tests.
- For example, declare UTF8String::append in UTF8String.h, implement it in UTF8String.cpp, and keep the input-iterator constructor in UTF8String.hpp. Link the shared implementation through FlintCore.
- When a recurring design decision or a new user convention emerges, update the relevant skill and example as part of the change. Keep project documentation synchronized and remove stale guidance. Record reusable decisions, not a task log.

- Minimize mutable globals. Group related state in a type with an explicit owner and lifetime.
- Prefer project-owned string and path types. Keep standard-library storage inside wrappers and make encoding, view, and native-path conversions explicit at boundaries.

- Use UTF-8 without BOM, LF, a final newline, and four spaces per indentation level. Never indent with tabs.
- In FlintEngine, use the fixed-width integer aliases from `Domain/Type.h`. Suffixes count bytes. Use `ui1`, `ui2`, `ui4`, `ui8` for unsigned 8/16/32/64-bit values and `si1`, `si2`, `si4`, `si8` for signed values. Preserve external API types where required.
- Prefix private data members with `m_`. Use no prefix for public data members, including implicit public members of structs. Prefix every local variable with `_`, including local constants and references. Variables declared in a for-loop header may omit the prefix. Keep parameters separate. Use lowercase after the local prefix to avoid reserved C++ identifiers.
- Match color channel parameters to their members. Use `r, g, b, a` for public channels and `m_r, m_g, m_b, m_a` for private channels.
- Break constructor initializers onto separate lines, including the first. Indent one level and align the leading colon and commas, each followed by one space.
- Use Allman braces. Always brace control-flow bodies, including a single return, break, or continue. Put the statement on its own indented line.
- Space binary operators and separate elements with a comma and a space. Pad the inside of nonempty initializer braces. Keep empty braces as `{}`.
- For multiline braced returns, put `return` on its own line, align both braces with it, and indent one element per line with no trailing comma on the last element. Preserve this layout when formatting.
- Group statements by intent. Separate validation, preparation, and execution with blank lines where distinct. Keep tightly related statements together.
- Explain non-obvious intent in concise English. Use `// NOTE:` for rationale or invariants and `// TODO:` for concrete deferred work. Prefer one line, at most two. Skip comments that repeat the code.

```cpp
Window::Window(HWND handle, Name taskName, Name windowName)
    : m_handle(handle)
    , m_taskName(taskName)
    , m_windowName(windowName)
{
}

if (segments < 3 || radius <= 0)
{
    return;
}

// NOTE: Share the first vertex across both triangles.
const auto _base = static_cast<ui4>(m_vertices.size() - 4);
m_indices.insert(m_indices.end(), { _base, _base + 1, _base + 2 });
m_indices.insert(m_indices.end(), { _base, _base + 2, _base + 3 });
```

```cpp
return
{
    ColorDetail::PackNormalized(m_r),
    ColorDetail::PackNormalized(m_g),
    ColorDetail::PackNormalized(m_b),
    ColorDetail::PackNormalized(m_a)
};
```

Use the project formatter where available. Inspect grouping, comments, and control flow manually. Verify affected builds or tests.

When the user refines a convention, update the relevant rule and example, apply it to the current implementation, and align formatter settings where practical. Keep repository and personal copies of cpp-coding-style consistent when both are installed. Preserve unrelated edits.
