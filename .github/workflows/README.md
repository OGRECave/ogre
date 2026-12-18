## Workflow lockfile

`actions.lock` records the commit of every action these workflows use, and every action a workflow uses must be listed in it.
After adding or changing a `uses:` line, install the GitHub CLI extension once (`gh extension install github/gh-actions-lock`), run `gh actions-lock` at the repository root and commit the updated `actions.lock` with the workflow change.
See https://docs.github.com/en/actions/how-tos/secure-your-work/lock-workflow-dependencies
