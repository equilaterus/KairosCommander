# Kairos Commander

![Kairos Commander](https://raw.githubusercontent.com/Broky-s-Toolkit/art/d7a5c408a4a687809a93c6fa30de0682166ada74/ai/commander.png)

Kairos Commander is a lightweight Linux-first IDE for agent-assisted development,
written in C99 with raylib and ImKairos. It embeds normal shells and Claude Code in
the same native PTY terminal instead of implementing another coding agent.

## Build

Requirements: GCC, raylib 5.5, POSIX PTYs, and Git submodules.

```sh
git submodule update --init --recursive
sh run/build-linux.sh
sh run/test-linux.sh
sh run/run-linux.sh
```

Pass a project directory to open it directly:

```sh
bin/dbg-linux/kairos-commander /path/to/project
```

## VSCodium: build and run with F5

Open this repository as a folder, not an individual source file:

```sh
codium /home/dacanizares/source/KairosCommander
```

Press `F5` and choose **Kairos Commander (this project)** if VSCodium asks. The
included launch configuration builds the executable and opens this repository in
Commander. The CodeLLDB extension is required; it is already installed on the
development machine.

Commander starts with three docked panels. Drag a title bar to move a panel; the
existing immediate-mode preview shows the available targets. Drop on the small blue
target to dock, drop elsewhere to float, or hold `Shift` while dropping to disable
docking. Dropping onto an occupied target swaps the panels. **Dock all** restores the
default Project, Editor and Terminal layout.

In the **Project** panel, click a directory to expand it and click a file to open it
in **Editor**. Use `Ctrl+S` or **Save**, and `Ctrl+Shift+S` or **Save all**, to write
changes.

Claude integration is enabled when `claude` is on `PATH`. It deliberately inherits
the user's environment and runs in the project root. No API key is read or stored by
Kairos Commander.

On Linux, install Claude Code using the current command from the
[official setup guide](https://code.claude.com/docs/en/overview):

```sh
curl -fsSL https://claude.ai/install.sh | bash
claude --version
claude
```

The first `claude` run guides you through subscription authentication. Restart
VSCodium after installing so its inherited `PATH` includes the CLI. Then run
Commander with `F5`, press **Claude**, and the real Claude Code CLI opens in the
embedded PTY with the selected project as its working directory. `/init` can create
a project `CLAUDE.md`, and `/doctor` checks the Claude Code setup.

## Optional project commands

Create `.kairos-commander.ini` only when the defaults are not suitable:

```ini
[commands]
build = make
run = ./bin/game
test = make test
clean = make clean
```

See [the technical plan](docs/technical-plan.md) and
[manual integration checklist](docs/manual-tests.md).
