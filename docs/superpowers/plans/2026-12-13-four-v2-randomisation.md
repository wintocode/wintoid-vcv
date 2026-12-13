# FourV2 selective randomisation

- [x] Add failing Rack-linked tests in `tests/test_four_v2_rack.cpp` for all 54 IDs, selection scopes, history, Initialize, Randomize and complete restores including absent data.
- [x] In `src/FourV2/FourV2.cpp`, use Rack eligibility flags directly, constrain edits to originally eligible controls, persist disabled IDs, and add standard checked menus with one settings-only history action per edit. Leave processing and Initialize alone. Document in `README.md`.
- [x] Run `make -C tests rack-run` and FourV2 regressions, build and package, verify isolated installation, then hand off normal-profile installation and visual checks.
