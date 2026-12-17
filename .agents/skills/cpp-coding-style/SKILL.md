---
name: cpp-coding-style
description: Apply the user's C++ style when writing, editing, reviewing, or formatting C++ sources, headers, and tests. Update the rules when the user gives C++ style feedback.
---

# C++ coding style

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
