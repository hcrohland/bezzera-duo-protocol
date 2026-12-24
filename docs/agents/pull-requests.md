# Pull requests: GitHub

The PR lifecycle for this repo — create, check, merge, review, and waiting on PR activity — via the `gh` CLI. Issue-side concerns (labels, dependencies, wayfinding, how tickets close) live in [`issue-tracker.md`](issue-tracker.md).

## Conventions

- **Creating a PR**: write the body with the `pr` skill (there is no PR template in the repo).

## Common operations

| Operation | Command |
|---|---|
| Create PR | `gh pr create --draft --title "..." --body "..."` (heredoc for multi-line bodies) |
| Check PR | sync to current `main` (`git merge origin/main`, resolve conflicts, push), then `gh pr checks <n>` — proceed only when every check is green and the PR is mergeable (`gh pr view <n> --json mergeable`) |
| Merge PR | **Check PR** (above), then `gh pr merge <n> --squash` |
| Review comments | `gh pr view <n> --comments` for review bodies; `gh api repos/<owner>/<repo>/pulls/<n>/comments` for inline comments |

## Waiting on events

`gh event listen --resource <pr-url> --event <type>` blocks until the event fires on the PR — push, not polling. Each event is a thin JSON object whose `data.api_url` points at the changed object — fetch it with `gh api` to learn what changed. Events that happen before the listener attaches are not replayed: read the resource once per listen for anything that landed earlier. The preview is github.com-only and needs an account with event subscriptions enabled; if the command errors on start, poll instead — see **Polling fallback** below.

Event types — pass several comma-separated to listen for all of them:

- `com.github.pull_request.check_suite.status.changed.v1` — a check suite on the head commit completed. To wait for CI: after each event read `gh pr checks` — a PR has several check suites and each fires its own event — and move on only when every suite on the head commit is green; confirm a run exists for the head SHA before trusting green (`gh run list --branch <head-branch> --limit 1`), as CI may not have registered every suite yet.
- `com.github.pull_request.review.submitted.v1` — a review was submitted. The event names the review; fetch it with `gh api` to see its state (`APPROVED` / `CHANGES_REQUESTED` / `COMMENTED`) and read its inline comments.
- `com.github.pull_request.state.changed.v1` — the PR changed state — merged, closed, reopened, marked ready for review, or converted to draft. Fetch the PR to see which transition happened.
- `com.github.pull_request.head.changed.v1` — the head branch changed, e.g. after a push. It fires on any push, including your own.
- `com.github.pull_request.merge_conflict.v1` — the PR has a merge conflict. The closest signal for a branch falling behind main, but it fires only on a real conflict — behind without a conflict is silent, so staying in sync stays a git check.

## Polling fallback

Polling commands for waiting on PR activity when `gh event listen` is unavailable.

### Waiting for CI

- Quiet wait, preferred: `gh run watch <run-id> --exit-status > /dev/null` as a background command, then a single `gh pr checks <n>` read on wake — `gh pr checks --watch` reprints the full check table every poll and floods the transcript.
- **Gotcha**: right after a push, no run may exist yet, and a check-based gate can report green early — before the main CI jobs start, only CodeQL is listed. Confirm a run exists for the head SHA before trusting green: `gh run list --branch <head-branch> --limit 1`. Applies both when waiting between commits and before merging. Beyond that, `gh pr checks --watch` exits as soon as the checks that are *registered* pass — before the main CI jobs start, only CodeQL is listed, so it can report green early. Use it to block, then confirm a run exists for the head SHA before acting on the result: `gh run list --branch <head-branch> --limit 1`. Applies both when waiting between commits and before merging.

### Waiting for a review

- Take the count of submitted reviews, then poll until it grows: `gh api repos/<owner>/<repo>/pulls/<n>/reviews --jq '[.[] | select(.submitted_at != null)] | length'`. When it grows, read the new review and its inline comments.