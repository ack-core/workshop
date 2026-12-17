---
name: editor-scenario-writer
description: Skill to write an editor scenario
disable-model-invocation: true
---

We are adding a new scenario for the editor (`package/wasm_editor/scenarios.js` which are launched by `build_and_run_editor_scenarios`).
The scenario should test an interaction in the editor. Study `package/wasm_editor/editor.html` and find a single user's action (THE_ACTION) that is not already tested.
It's ok if that particular action can be performed only after some other actions - we just don't use `EXPECT_*` for them.

Do these steps in exact order:

1. Switch the repo to the fresh master. Make a branch named `test/editor_<action_short_description>` and switch to it.
2. Study some existing scenarios and how they work. Implement a new scenario for THE_ACTION 
   - Assertion line is the only information available if the scenario fails. Make sure that different checks don't end up on the same line.
   - Editor scenarios are screenshot-checked so the scenario should end up on a static picture that shows THE_ACTION working
   - Some inspection panels have sliders to set visual at specific moment - use them if needed
3. Commit the implementation
4. Build and run editor scenarios (`build_and_run_editor_scenarios`). Check the exit code and output for fails.
5. A new scenario saves its screenshot ref on the first run: view it, it must show THE_ACTION working, then commit it.
6. Fix the scenario if it is wrong, fix the code if the new scenario actually found a problem. If the scenario changed, delete its ref so it is regenerated.
7. Commit the fixes, go to step 4 if there were fixes
8. Push the branch to origin
9. Using gh cli create a PR to master. Make PR's title with format `[EDITOR] <Very short title made from the action description>`. In the PR's body place very short description of what is tested.
10. Request PR review from repo-owner
