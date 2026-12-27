# Agent skills

These are [Matt Pocock's skills](https://github.com/mattpocock/skills) for working on Emerald with a coding agent. 
Claude Code loads them from this folder when it opens the repository, so there is nothing to install.

They are unmodified copies, used under the [MIT licence](LICENSE). [`skills-lock.json`](../../skills-lock.json) records 
the commit each one came from.

## Before first use
Run `/setup-matt-pocock-skills` once. It asks where issues are tracked and which triage labels to use, and writes the 
answers to `docs/agents` for the other skills to read. It also adds a section to `CLAUDE.md` or `AGENTS.md`, and creates 
any missing labels on GitHub. This has not been done for Emerald yet.

## Where to start
Type `/ask-matt` to find the right skill for what you are doing. The main ones are:

| Skill | Use it to |
|---|---|
| `/grill-with-docs` | Be interviewed about an idea, recording terms in `GLOSSARY.md` and larger decisions in `docs/adr` |
| `/to-spec`, `/to-tickets` | Turn the conversation into a spec, then into tickets |
| `/implement` | Build a spec or ticket, with tests first and a review at the end |
| `/tdd` | Build one behaviour at a time, starting from a failing test |
| `/diagnosing-bugs` | Track down a hard bug or a performance regression |
| `/code-review` | Review a branch against the coding standards and against its spec |
| `/improve-codebase-architecture` | Find the parts of the code most worth restructuring |

Some only run when you type their name. The agent can also pick up others, such as `tdd` and `code-review`, by itself.

Two things to know:
- `/implement` commits to the current branch, so start from a feature branch. `/to-spec` and `/to-tickets` publish to the 
issue tracker.
- `/code-review` here replaces Claude Code's built-in command of the same name. It checks standards and the spec, and is 
not a general hunt for bugs. Ask for that separately.

## Updating
From the root of the repository, with Node.js installed, run
```shell
npx skills@latest update -p
```
and review the changes like any others. An update replaces the copies here, so an edit made in this folder can be lost.
