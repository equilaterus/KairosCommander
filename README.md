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

Claude integration is enabled when `claude` is on `PATH`. It deliberately inherits
the user's environment and runs in the project root. No API key is read or stored by
Kairos Commander.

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
