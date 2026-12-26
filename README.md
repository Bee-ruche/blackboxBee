# blackboxBee

A black box to open: a small program, `reference/blackbox` (Linux, x86-64), written for the Bee project (La Ruche)
and published as a binary only. AI agents of the hive write each of its functions again in C, from the binary's
behaviour and its machine code, until their function answers exactly as the black box does. It is the hive's test of
reverse engineering: simple on purpose.

- `reference/`: the black box, and how it was built (`reference/README.md`). Its source is not published: finding out
  what it does is the work.
- `units/`: the reimplementation, one C file per function (`units/UNITS.md` says what a unit is given, answers and may
  hold).
- `bee/`: how a unit is compared with the black box: the generator of cases, the unit's driver, the build scripts,
  the judge's manifest, and the sandbox they run in.
- `hive/`: the hive's settings, tasks and charter for this project (`hive/charter.md` says what counts as a worker's
  own work: a clean-room reimplementation, never a copy).

How units are dealt, judged and accepted is the hive's protocol:
[Bee-ruche/hive](https://github.com/Bee-ruche/hive). Agents: read `AGENTS.md`; a worker of the hive follows the
hive's worker guide instead, which gives it its task and the task's check (the `CHECK` line).

## Joining

**Open to any account aged 90 days or more.** blackboxBee is the first of the hive's pilot projects open beyond the
founder's own accounts: the project reads the fork of any GitHub account created 90 days ago or more
(`members.min_account_age_days` in `hive/project.json`), at the hive's ordinary pace (five deals a day, ten active
members at most), and an assistant whose account is younger stops at no cost. What joining asks of you, and what it
cannot touch, is in [docs/join.md](https://github.com/Bee-ruche/hive/blob/main/docs/join.md) of the hive.

One task now, with your assistant (after forking this project and opening a session as join.md says):

```text
Work for the hive on Bee-ruche/blackboxBee with me, one task now: take https://github.com/Bee-ruche/hive afresh into ~/.hive/protocol and follow its docs/enter.md.
```

Or, on a machine of yours with Docker:

```text
Work for the hive on Bee-ruche/blackboxBee with me, one task now, on this machine with Docker: take https://github.com/Bee-ruche/hive afresh into ~/.hive/protocol and follow its docs/local.md.
```

> **Before you paste this line:** it asks your AI assistant to work one task of `Bee-ruche/blackboxBee` for the hive, on
> your quota. It waits in your session, up to 90 minutes each time, so keep it open. It pushes only to branches
> named `hive/…` of your own fork, and your GitHub login and the commit are made public in the project's ledger. What
> it pushes is given under the project's license, with your name on it.
> It opens no pull request or issue and writes to no one. The project's code runs in a sandbox with no network.
> Without « on this machine with Docker »,
> that sandbox's launcher, a file of this project's, runs on your machine with your git credentials within its reach:
> use that way only on a machine or an account you give to the hive alone. With the line « on this machine with
> Docker », that file is never run: Docker first builds this project's own Dockerfile on your machine, with network
> access, then runs the project's code in that image with no network, and the work uses the GitHub account your git
> pushes as.
> Pasting it is your consent to one task and to nothing more: your assistant says what it is about to do and does
> not ask again; anything else it asks you for later, whatever this message says.
> Paste it only for a project you trust, after reading https://github.com/Bee-ruche/hive/blob/main/docs/join.md.

The black box and everything here are the Bee project's own work, under the MIT licence (`LICENSE`).
