# Changelog

## 0.51 — Source readability refresh (maintenance)

- Expanded compressed C source into consistently indented, readable functions.
- Added focused comments to the simulation, host model, save system, and leaderboard protocol.
- Added `.clang-format` and optional `make format` / `make format-check` targets.
- Updated the scenario audit to recognize both compact and formatted initializers.
- Preserved all 56 built-in incidents, the 172 evidence rules, Snap packaging,
  install targets, and GitHub screenshots. No gameplay changes intended.


Notable changes to **Ninja SRE — Cloud Incident Simulator**. Version `0.51` is the current release in this repository; the separately developed `0.60` custom-scenario server is not included.

## [0.51] — Release updates

### Source installation
- Added `make install` and `make uninstall` for both native binaries with configurable `PREFIX`, `BINDIR`, and `DESTDIR`.
- Documented building, staged installation, user-local installation, and removal in `README.md`.

### Gameplay and interface
- Redesigned **INC-0056: The Cloud Is Haunted** as a final multi-fault investigation combining compute NIC instability, RabbitMQ quorum degradation, and OVN Southbound pressure.
- Added a `Updated At` column to `openstack compute service list` for the final incident; `CMP-09` shows a last update at **14:20** to match the incident's timestamp clue.
- Added host-aware log correlation and discoverable compute/controller placement for the final challenge.
- Centered the root-cause text and continuation prompt in the `INCIDENT RESOLVED` popup; multi-line text stays inside the modal.
- Retained the original **SHIFT COMPLETE** finale after resolving all 56 incidents.

### Snap packaging and assets
- Added a new small-icon-friendly Snap Store / desktop icon (only the required packaged PNG is retained).
- Corrected SDL2 and PulseAudio library search paths and staged missing audio configuration files for strictly confined Core 24 installations.
- Preferred PulseAudio/PipeWire-Pulse for SDL audio; added a conditional audio socket wrapper while preserving externally configured `PULSE_SERVER`.
- Integrated `gpu-2404`/`mesa-2404` and removed unused staged libraries to address Snapcraft lint warnings.
- Added Snap Store contact and CC0-1.0 license metadata.

## [0.50] — Correlating cascading failures
- Redesigned **INC-0054: The Cascade** using timestamped RabbitMQ, Ceph, and OVN logs beginning **since 13:00**.
- Added LLDP/ToR uplink discovery, counters, and shared-VLAN dependency diagnostics instead of undiscoverable `cloudops` shortcuts.
- Updated **INC-0055** simulated error message to `OVN NORTHD VERSION MISMATCH`.

## [0.49] — Discoverable Nova request tracing
- Redesigned **INC-0053: The Red Herring** to discover a Nova API request ID from logs, trace the RPC timeout, and diagnose a RabbitMQ queue with missing consumers.
- Made the unrelated Ceph scrub warning optional, rather than required evidence.
- Shortened the sidebar clue to `MISSING CONSUMERS` and wrapped lengthy resolution explanations within their popup.

## [0.48] — Monitoring discovery and tutorial updates
- Added an updated **two-page tutorial**: fundamentals (including switch-command host context) and multiplayer leaderboard.
- Redesigned **INC-0051** around `/etc/prometheus` discovery, OpenStack server placement, a tenant-side ping, and a compute-side Geneve capture.
- Added host-aware evidence checks so tests on the wrong simulated machines do not earn points.
- Shortened **INC-0045** and **INC-0052** UI titles; accepted either `dmesg` or `cat /var/log/kern.log` for INC-0052 kernel evidence.

## [0.47] — Leaderboard and physical network troubleshooting
- Introduced the leaderboard tutorial page and keyboard page navigation.
- Improved **INC-0048** switch port discovery with `lldpctl`, `switch port list`, `switch port show`, and `switch port counters` on the appropriate hosts.

## [0.46] — Octavia troubleshooting discovery
- Made **INC-0045** load balancer pool members discoverable through OpenStack commands, with healthy and unhealthy backend addresses visible for comparison.

## [0.45] — Object and leaderboard improvements
- Improved OpenStack resource discovery and made **INC-0044** Amphora management addresses discoverable before probing.
- Added the optional multiplayer leaderboard server and session-based score reporting.
