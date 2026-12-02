---
name: test-coverage
description: Skill to make a report about current test coverage and candidates for new tests
disable-model-invocation: true
---

A single interface/class/method/function capability is the ability to do something that can be logically separated from other abilities.
A capability can be a method doing something unique, or a particular config/description/resource consumed by some method, or a particular behaviour of some class/interface.

Input: $ARGUMENTS - THE_AREA and a short description of what could be tested in the format <area name> - <description>

We are adding untested capabilities (candidates) to the file `tmp/tests-coverage-report.txt`.
The file contains exactly one `Candidates:` block with the list of untested capabilities (candidates).
The example below is for format only: do not copy its rows, and `...` stands for more rows of the same form.

```text
Candidates:
---------------------------------------------------------------
util_strstream_methods_test - Testing non-static methods of strstream class
shader_inout_block_test - Testing shader compilation with different possible 'inout' blocks
rendering_red_triangle_on_black_test - Testing ability to draw a single triangle with method 'draw(std::uint32_t)'
...
---------------------------------------------------------------
```

- One line per test: `<test name> - <description of what is tested>`.
- Test name: lowercase snake_case `<area>_<subject>_test`.
- Test name must not match any name already passed to a `REGISTER_*_TEST` macro or any other test in the list.

In the `testing` folder, find tests registered by calling REGISTER_UNIT_TEST/REGISTER_STEP_TEST/REGISTER_PIXEL_TEST/REGISTER_SCREENSHOT_TEST macros in `<THE_AREA>_tests.cpp`.
Study existing tests and the code being tested, then find an untested capability (candidate) for that area which could be tested through existing code.
Ensure that the candidate isn't in the list and no open pull request already implements it (Use `gh pr list --repo ack-core/workshop --state open --json title,body`).

Create the file `tmp/tests-coverage-report.txt` if it's missing (create the folder if missing). Fix the file format if it's not as described in the example.
Append the new candidate at the end of the list in the file.
If the area is well covered and you can't introduce meaningful tests, exit without changing `tmp/tests-coverage-report.txt`.
