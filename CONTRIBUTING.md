# Contributing

Thanks for considering a contribution to Capitalism Game Core. This project is
an early C++17 simulation prototype. Small, focused changes with clear evidence
are easiest to review.

## Before you start

- Check the README and current milestone documents to understand the prototype
  and its scope.
- For a large feature or a change to economic rules, open an issue or discussion
  first so maintainers can agree on the direction before implementation.
- Avoid bundling unrelated cleanup with a feature or bug fix.

## Set up a change

1. Fork the repository on GitHub.
2. Clone your fork and enter the project directory:

   ```bash
   git clone https://github.com/<your-account>/CapitalismGameCore.git
   cd CapitalismGameCore
   ```

3. Create a branch from the latest `main`:

   ```bash
   git switch main
   git pull origin main
   git switch -c <type>/<short-description>
   ```

   Examples: `fix/save-version-docs`, `feature/market-report`,
   `docs/contribution-guide`.

4. Make the smallest complete change that addresses the issue. Keep simulation
   rules in the core, and keep CLI presentation and parsing in the runner.

## Build and check

For code changes, build and run the test suite:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

For documentation-only changes, check formatting and verify links you add or
change. Do not include generated `build/` or `ninjabuild/` output in a pull
request.

Before committing, review the full diff and check for whitespace errors:

```bash
git diff --check
git status --short
```

If a check cannot be run, state that in the pull request and give the reason.

## Open a pull request

1. Commit the change with a short message that describes what it does.
2. Push the branch to your fork:

   ```bash
   git push -u origin <type>/<short-description>
   ```

3. On GitHub, open a pull request from your branch into this repository's
   `main` branch.
4. Fill in the pull request description with:
   - **Purpose:** the problem or need being addressed.
   - **Changes:** the important implementation or documentation changes.
   - **Verification:** commands run and their results.
   - **Limitations:** known gaps or decisions that need maintainer input.
   - **Related issue:** a link, when applicable.
5. Respond to review comments with follow-up commits on the same branch. Keep
   the pull request focused as its scope is discussed.

Do not include credentials, private logs, or generated build artifacts. The
local `game-reviews/` archive is Git-ignored; do not force-add it to a pull
request.
