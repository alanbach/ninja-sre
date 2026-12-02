# Ninja SRE — Cloud Incident Simulator

**A retro-styled, hands-on SRE and OpenStack troubleshooting game for Linux. Designed by humans, made by AI.**

Work through **56 simulated cloud incidents** by investigating virtual Linux hosts, OpenStack services, OVN/OVS, Ceph, networking, and more. Collect evidence, identify the cause, and resolve each incident. The game runs locally; commands entered into its terminal operate on **simulated infrastructure**, not your real machines.

[**Install Ninja SRE from the Snap Store →**](https://snapcraft.io/ninja-sre)

**Current release:** `0.51` · **Platform:** Linux (X11 or Wayland via SDL2) · **Rendering:** 1280 × 720 software framebuffer · **Language:** C17

## Screenshots

Actual screens rendered from **Ninja SRE v0.51**. Click any image to view it at full resolution (1280 × 720).

| Opening screen | Incident investigation |
| :---: | :---: |
| [![Ninja SRE pixel-art opening screen](assets/screenshots/title-screen.png)](assets/screenshots/title-screen.png) | [![Investigating an incident using the simulated terminal and datacenter topology](assets/screenshots/incident-investigation.png)](assets/screenshots/incident-investigation.png) |
| **In-game tutorial** | **Multiplayer leaderboard** |
| [![Tutorial showing navigation and host-local diagnostics](assets/screenshots/tutorial.png)](assets/screenshots/tutorial.png) | [![Leaderboard ranking and progress for connected players](assets/screenshots/leaderboard.png)](assets/screenshots/leaderboard.png) |

## Install from the Snap Store

For Ubuntu and other systems with Snap support:

```bash
sudo snap install ninja-sre
ninja-sre
```

To start a fresh campaign instead of resuming your save:

```bash
ninja-sre --new-game
```

## Build and install native Linux binaries

On Ubuntu 24.04 (or another Ubuntu release with SDL2 development packages):

```bash
sudo apt update
sudo apt install -y build-essential pkg-config libsdl2-dev python3

make -j"$(nproc)"
./ninja-sre
```

The build produces two executables in the project root:

| Executable | Purpose |
| --- | --- |
| `./ninja-sre` | Main game; plays the built-in 56-incident campaign |
| `./ninja-sre-leaderboard` | Optional local/LAN multiplayer leaderboard server |

### Install the binaries

To install both executables to `/usr/local/bin` (the default location):

```bash
sudo make install
ninja-sre
```

The native installation places `ninja-sre` and `ninja-sre-leaderboard` on your executable path. It does **not** install a Snap or desktop launchers. If `/usr/local/bin` is not in your `PATH`, add it or invoke the program by its full path.

To use a custom prefix, or install without root permissions:

```bash
make install PREFIX="$HOME/.local"
# Run with: ~/.local/bin/ninja-sre
```

To stage an install for packaging without modifying your system:

```bash
make install DESTDIR=/tmp/ninja-sre-stage
# Binaries land under /tmp/ninja-sre-stage/usr/local/bin/
```

Remove both executables using the **same prefix** you used at installation:

```bash
sudo make uninstall                     # Default /usr/local/bin install
# Or: make uninstall PREFIX="$HOME/.local"
```

**Tip:** If you installed Ninja SRE via `sudo snap install ninja-sre`, manage that installation with `snap` rather than `make`.

Additional commands:

```bash
./ninja-sre --help                      # Game options
./ninja-sre --self-test                 # Campaign regression tests
./ninja-sre-leaderboard --self-test     # Leaderboard regression tests
make audit                              # Inspect scenario evidence rules
make format                             # Reformat source (requires clang-format)
make format-check                       # Check formatting (requires clang-format)
make clean                              # Remove locally built objects/binaries
make install                            # Install game + leaderboard to /usr/local/bin
make uninstall                          # Remove installed binaries
```

The boot artwork, fonts, and audio effects are compiled into the program, so **no external image or sound assets are needed** for the native build.

## Build the Snap from source

The Snap uses **Ubuntu Core 24**, strict confinement, and the same SDL2 game executables. Install Snapcraft:

```bash
sudo snap install snapcraft --classic
```

Configure a supported Snapcraft build provider (LXD or Multipass) on your Ubuntu machine if you haven't already. Then, from this repository's root directory:

```bash
snapcraft
```

Alternatively, for a step-by-step build and pack:

```bash
snapcraft build
snapcraft pack
```

The resulting file is named similar to `ninja-sre_0.51_amd64.snap` (or `arm64` on ARM). Test it locally:

```bash
sudo snap install --dangerous ./ninja-sre_0.51_amd64.snap
ninja-sre
```

Adjust the filename for your architecture. If Ninja SRE is already installed from the Store, use a separate test environment or manage the existing installation before installing a local revision. A locally installed `--dangerous` Snap does **not** receive automatic Store updates until you switch back to a Store revision.

The package stages SDL2, PulseAudio, and ALSA configuration and uses Canonical's `gpu-2404` interface with the `mesa-2404` provider. For an installed Snap, inspect connections with:

```bash
snap connections ninja-sre
```

To publish a built revision to your own Store channel:

```bash
snapcraft upload --release=beta ninja-sre_0.51_amd64.snap
```

Publishing requires ownership of the snap name and an authenticated Snapcraft account. The public listing is at **https://snapcraft.io/ninja-sre**.

## Play and troubleshoot

- **Enter:** Start or resume the shift; continue after resolving an incident.
- **Left / Right arrows:** Navigate tutorial pages.
- **F1:** Help · **F5:** Save · **F9:** Load.
- **Tab:** Command completion · **Up / Down:** Per-host command history.
- **Ctrl+L:** Clear terminal · **Esc:** Exit/close a popup.

Explore the simulated environment using commands such as `help`, `ssh <host>`, `hostname`, `ip`, `journalctl`, `openstack`, `ceph`, and `ethtool` when appropriate for the current incident. Some commands only make sense on a specific simulated host—use discovery tools rather than guessing hostnames, paths, or interfaces.

The campaign automatically resumes saved progress on normal startup. Your first incident tutorial also covers the optional leaderboard.

## Optional multiplayer leaderboard

Start a server in another terminal:

```bash
./ninja-sre-leaderboard
```

Or run it without a graphical window:

```bash
./ninja-sre-leaderboard --headless --bind 0.0.0.0 --port 4747
```

Inside the game's simulated terminal, connect with:

```text
join SERVER_IP:4747 USERNAME
leaderboard
leave
```

Replace `SERVER_IP` and `USERNAME` with the server address and your player name. The board is **ephemeral** (it resets when the server exits) and is intended for trusted networks, not public Internet exposure.

When installed as a Snap, the leaderboard server can be launched using:

```bash
ninja-sre.ninja-sre-leaderboard
```

**Version 0.51** provides the built-in campaign and the optional leaderboard. The YAML-hosted custom-campaign server belongs to the separate **0.60 development series**, not this release.

## Project layout

```text
ninja-sre-0.51/
├── src/                     # Game, scenarios, renderer, save system, leaderboard
├── snap/
│   ├── snapcraft.yaml       # Strictly confined Snap packaging
│   ├── gui/                 # Desktop launchers and required Snap icon
│   └── local/               # Audio runtime wrapper
├── tools/
│   └── audit_scenarios.py   # Scenario evidence audit
├── assets/
│   └── screenshots/         # Four screenshots linked from this README
├── .clang-format               # Shared C formatting rules
├── Makefile
├── README.md
└── CHANGELOG.md
```

The only standalone images are the **required Snap icon** and the **four README screenshots**. Gameplay art and sounds are embedded in the C source. Build outputs, old screenshots, and historical test logs are intentionally excluded from this repository package.

## Source formatting and contributions

This repository uses a shared `.clang-format` configuration (4-space indentation,
readable control flow, and consistent spacing). The source is organized around
three main areas: the game and simulated incidents (`game.c` and `scenarios.c`),
the host-local command model (`host_model.c`), and the optional leaderboard
client/server (`leaderboard_client.c`, `leaderboard_server.c`, and
`leaderboard_proto.c`).

To apply formatting in a development checkout:

```bash
sudo apt install -y clang-format
make format
make format-check
```

The large static pixel-art and font tables in `src/boot_scene.c`, `src/font.c`,
and `src/term_font.c` are intentionally excluded from automatic formatting.
For behavior changes, run `make`, `./ninja-sre --self-test`,
`./ninja-sre-leaderboard --self-test`, and `make audit`.

## License and contact

**Ninja SRE project source and original artwork:** [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/) (public-domain dedication), as declared in `snap/snapcraft.yaml`. Third-party tools, libraries, and Snap content providers retain their own licenses.

**Creator:** Alan Baghumian · **Contact:** alan@technotux.org  
**Snap Store:** [snapcraft.io/ninja-sre](https://snapcraft.io/ninja-sre)
