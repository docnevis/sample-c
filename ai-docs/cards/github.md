---
module: .github/
files: 2
source: d71c42da7bd3eb36
generated_by: DocNevis (claude-haiku-5-5)
---

# .github/

## Purpose

A GitHub Actions workflow that runs the docnevis action to check documentation on pull requests and to open or update a pull request with doc fixes after pushes to main. It also has a Dependabot config that checks weekly for new releases of the Actions it uses. No code consumes these files.

## Key files

- `.github/workflows/docs.yml`: Defines the "Docs" workflow: triggers, permissions, concurrency, checkout, and the docnevis/docnevis@v0.1.1 step with its mode and fail-on inputs.
- `.github/dependabot.yml`: Weekly Dependabot check of `github-actions` updates at `/`, which opens pull requests when a used Action gets a new release.

## Public surface

- Workflow name: "Docs"
- Triggers: pull_request and push to branches [main]
- Job id: docnevis (runs on ubuntu-latest)
- Action used: docnevis/docnevis@v0.1.1, with inputs mode and fail-on
- Secret read: ANTHROPIC_API_KEY (passed as env to the action)

## How it works

The job checks out the repo with fetch-depth 0 so docnevis can compare a pull request with its base. On pull_request events, mode resolves to report and fail-on to any, so the check reports and fails when docs need attention. On push events to main, mode resolves to pr and fail-on to never, so docnevis opens or updates a pull request with doc fixes without failing the run. The concurrency group is keyed on github.ref, and cancel-in-progress is true only for pull_request events, so a newer push waits and replaces an older waiting run instead of cancelling a running one.

## Watch out for

- fetch-depth: 0 must stay. Without full history, the PR-versus-base comparison breaks.
- The job needs contents: write and pull-requests: write, set at workflow level, to push a branch and open a PR. Lowering them breaks the push-mode fix PRs.
- docnevis/docnevis is pinned to the exact release @v0.1.1, so upstream changes reach this repo only through a Dependabot pull request or a manual version bump.
- ANTHROPIC_API_KEY comes from repo secrets. Pull requests from forks typically do not receive secrets, so the action may fail there.
- The mode and fail-on expressions are the only thing that separates PR gating from main-branch fixing. Editing one without the other changes whether pushes to main can fail the workflow.
- The concurrency group uses github.ref, so pull request runs (refs/pull/N/merge) and main runs use separate groups.
