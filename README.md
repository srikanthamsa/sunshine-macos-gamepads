<div align="center">

# Sunshine macOS Virtual Gamepads with OpenJoystickDriver

**Add virtual gamepad support to a Sunshine macOS host. Moonlight clients can send controller input to games on the
Mac through OpenJoystickDriver (OJD), without disabling SIP or purchasing Virtual HID Broker.**

![macOS](https://img.shields.io/badge/macOS%2014.2%2B-arm64%20%7C%20x86__64-000000?logo=apple&logoColor=white)
![Pads](https://img.shields.io/badge/virtual%20pads-up%20to%204-18b87b)
![SIP](https://img.shields.io/badge/SIP-stays%20enabled-18b87b)
![OJD API](https://img.shields.io/badge/OJD%20API-v1alpha2-orange)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)

[**Setup**](#setup) · [**How it works**](#how-it-works) · [**What works**](#what-works) ·
[**OJD compatibility**](#ojd-version-compatibility) · [**Building**](#building-from-source) ·
[**Troubleshooting**](#troubleshooting) · [**Why not SIP**](#why-not-just-disable-sip)

<img src="docs/images/hero.png" alt="Moonlight client to Sunshine to the nexus-ojd bridge to OpenJoystickDriver to macOS HID" width="100%">

</div>

> [!NOTE]
> This is a fork of [Sunshine](https://github.com/SunshineStream/Sunshine), the self-hosted game stream
> host for Moonlight. Upstream does the hard part: capture, encode, transport, input parsing and the whole Moonlight
> protocol. This fork adds an OpenJoystickDriver-backed macOS virtual gamepad backend.

> [!IMPORTANT]
> **Upstream says gamepads do not work on macOS, and that is accurate.** The [feature
> matrix](https://docs.lizardbyte.dev/projects/sunshine/latest/) lists every emulated controller as unsupported on
> macOS. This fork changes that, but it depends on a third-party app being installed and configured. Read
> [Setup](#setup) before expecting controllers to appear.

> [!WARNING]
> **OJD compatibility is limited to alpha v2.** This bridge speaks endpoint API
> `openjoystickdriver/v1alpha2` and was verified with OpenJoystickDriver `0.6.0-alpha.2`. OJD 0.7.0 and newer use
> `v1alpha5` and are not compatible until this fork implements support for the newer endpoint protocol. See
> [OJD version compatibility](#ojd-version-compatibility).

## The problem

Creating a virtual HID device on macOS requires the entitlement `com.apple.developer.hid.virtual.device`. Apple
grants it per team, through an approval process that is **not** tied to account tier — a free Personal Team cannot
get it, and neither can a paid membership without approval.

| Platform | Gamepad emulation |
|---|---|
| Windows | ✅ paid Virtual HID Broker, or ViGEmBus |
| Linux / FreeBSD | ✅ |
| **macOS** | **❌ not supported upstream** |

The commercial answer is [Virtual HID Broker](https://github.com/LizardByte/libvirtualhid) — roughly $15/year or
$50 lifetime for a signed broker that already holds the entitlement. It works, and if you want the simplest path,
buy it and use stock Sunshine.

This fork is the free route. It found that the entitlement is not the only variable: what matters is *who holds it*.

## How it works

[OpenJoystickDriver](https://gitlab.com/xte/openjoystickdriver/OpenJoystickDriver) is a separately signed, notarized macOS app
that already holds the entitlement, and it exposes a documented local-socket API. Sunshine does not need to create
HID devices — it needs a program that can. So the fork drives OJD's endpoint instead.

```
Moonlight client (Bluetooth/USB controller)
        │  Moonlight controller packets
        ▼
Sunshine  ── platf::gamepad_update ──▶  nexus-ojd  ──▶  OpenJoystickDriver  ──▶  macOS HID
        │                                    │                 │                      │
        │                          JSON over AF_UNIX    IOHIDUserDevice          a real pad
        ▼
   video stream                                                        ──▶  the game
```

The bridge lives in [`third-party/nexus-ojd`](third-party/nexus-ojd). It batches Sunshine's input rate down to a
bounded publish rate, sends keep-alives so OJD's idle timeout does not fire, and can reconnect if OJD restarts.
The selected `GameControllerCompatible` persona exposes the virtual pad to macOS as a game controller.

## Setup

Requires macOS 14.2+, an Apple silicon or Intel Mac, and a Moonlight client.

### 1. Install OpenJoystickDriver

Install the OpenJoystickDriver **0.6.0-alpha.2** build compatible with this bridge. OJD has moved to GitLab; check
the [OJD release page](https://gitlab.com/xte/openjoystickdriver/OpenJoystickDriver/-/releases), and do not
install 0.7.0 or newer for this integration until its API support is updated. See
[OJD version compatibility](#ojd-version-compatibility).

```sh
open /Applications/OpenJoystickDriver.app
# if either permission is still denied:
/Applications/OpenJoystickDriver.app/Contents/MacOS/OpenJoystickDriver permission request
```

Input Monitoring and Accessibility are both required. Without them the virtual pad is created but refuses to start,
reporting `Input Monitoring denied`.

### 2. Enable the endpoint and mint a token

OJD installs no CLI by default; its own binary acts as one when invoked under the name `ojd`.

```sh
ln -sf /Applications/OpenJoystickDriver.app/Contents/MacOS/OpenJoystickDriver /usr/local/bin/ojd

ojd access enable --force
ojd access grant --token sunshine --scope read --scope control
```

The grant prints a token **once**. Copy it. It is a password: anything holding it can drive the virtual pads.

```sh
ojd --json access status | jq -r .socketPath
# /var/folders/.../com.openjoystickdriver.endpoint.sock
```

The socket path lives under `$TMPDIR` and changes when that directory is cleared, so re-read it if pads stop working
after a reboot.

### 3. Configure Sunshine

Either use the Web UI at `https://localhost:47990` → **Configuration → Input**, which now has an
**OpenJoystickDriver gamepads** section, or edit `~/.config/sunshine/sunshine.conf`:

```ini
controller = enabled
gamepad_driver = virtualhid
ojd_socket_path = /var/folders/.../com.openjoystickdriver.endpoint.sock
ojd_token = ojd_...
```

Both values are required. Leave either empty and the backend stays completely inert, so Sunshine behaves exactly as
upstream. Restart Sunshine afterwards.

### 4. Pair and play

Pair your Moonlight client, launch an app, use a controller. That's it.

## What works

Verified on macOS 27.2 (arm64), Sunshine `657f9b6`, with a real iPhone running the App Store Moonlight client and a
Bluetooth Xbox controller:

| | Status |
|---|---|
| Virtual pads from Moonlight clients | ✅ verified end to end |
| Bluetooth and USB controllers | ✅ transport is irrelevant — Moonlight sends packets, not devices |
| Input reaches the game | ✅ confirmed by reading back HID element values |
| Pad visible to the OS | ✅ `Xbox Adaptive Controller · 045e:0b0c` |
| Up to 4 pads simultaneously | ✅ verified 4/4 created, enumerated and torn down |
| Reconnect after OJD restarts | ✅ implemented with backoff (live restart testing is not documented) |
| SIP / AMFI | ✅ untouched — `csrutil status` stays `enabled` |
| 4 *concurrent* Moonlight clients | ⚠️ designed for it, not yet exercised |
| Rumble | ✅ forwarding for main motors, trigger motors, and stop commands; regression-tested with a fake endpoint |

### OJD version compatibility

This fork currently sends only `openjoystickdriver/v1alpha2`; the compatible OJD build tested here is
**0.6.0-alpha.2**. OJD **0.7.0+** uses `openjoystickdriver/v1alpha5`, so the current bridge will not connect to those
newer releases. The bridge needs an implementation of the newer endpoint protocol before upgrading OJD; version
negotiation alone is not sufficient. The upstream
[0.7.0 changelog](https://gitlab.com/xte/openjoystickdriver/OpenJoystickDriver/-/blob/main/CHANGELOG.md) describes
the protocol-version change.

The version change is separate from the controller mapping: `GameControllerCompatible` input behavior is not a
promise of compatibility with the newer endpoint API.

## Verify it works

```sh
# While moving a stick in Moonlight, expect:
#   Xbox Adaptive Controller | Microsoft | 045e:0b0c
ojd --json controller list

# Or from Sunshine's log:
grep "OpenJoystickDriver backend" ~/.config/sunshine/sunshine.log
# Info: Gamepad 0 uses the OpenJoystickDriver backend
```

If no pad appears, check that `gamepad_driver` is not `none` — Sunshine's input layer drops controller packets
before any backend is reached in that case.

## Building from source

Requires an Apple silicon or Intel Mac, macOS 14.2+, Xcode command line tools and
[Homebrew](https://brew.sh).

```sh
brew install cmake ninja boost ffmpeg opus nlohmann-json miniupnpc icu4c

git clone --recursive https://github.com/LuisSDI/sunshine-macos-gamepads.git
cd sunshine-macos-gamepads

# build-deps must be on a *tagged* commit, or FFmpeg resolves to a release that does not exist.
git -C third-party/build-deps fetch --depth 1 origin tag v2026.1017.131201
git -C third-party/build-deps checkout v2026.1017.131201

# Nested submodules: moonlight-common-c needs enet and nanors, and Sunshine's test
# target needs googletest. --recursive on the clone covers most of it, but these
# are the ones that bite on a shallow or partial clone.
git submodule update --init --recursive

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DSUNSHINE_ENABLE_TRAY=OFF \
  -DBUILD_TESTS=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-L/opt/homebrew/opt/icu4c@79/lib"

cmake --build build -j8
```

The app is `build/Sunshine.app`.

### Screen Recording will not stick on an ad-hoc build

This is the single most confusing failure in the whole setup, and it is a macOS behaviour rather than a Sunshine bug.

A CMake-built app is **ad-hoc signed**. Its designated requirement is `cdhash H"..."` — a hash of the exact binary.
That hash changes on every rebuild. macOS keys privacy grants to the designated requirement, so after a rebuild the
grant it holds no longer matches the running binary. System Settings shows **Screen Recording as enabled**, the app
still logs:

```
Error: No screen capture permission!
Error: Platform failed to initialize
```

and toggling the switch does nothing. Only `tccutil reset ScreenCapture` clears the stale record.

Two things make this worse, both fixed in this fork:

- The bundle identifier used to be `dev.lizardbyte.app.Sunshine` — **the same as upstream**. A grant made for an
  installed upstream Sunshine, or for an earlier build, was reused against a binary that never matched it. This fork
  now uses `dev.srikanthamsa.sunshine-gamepads`, so it owns a separate privacy record.
- A stable signing identity was never applied.

**Fix it by signing with any real certificate.** A free Apple Development certificate is enough — no paid account, no
Developer ID, no notarization:

```sh
security find-identity -v -p codesigning     # find your identity

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DSUNSHINE_ENABLE_TRAY=OFF \
  -DBUILD_TESTS=OFF \
  -DSUNSHINE_MACOS_SIGN_IDENTITY="Apple Development: you@example.com (TEAMID)" \
  -DCMAKE_EXE_LINKER_FLAGS="-L/opt/homebrew/opt/icu4c@79/lib"
```

With a certificate the designated requirement becomes
`identifier "dev.srikanthamsa.sunshine-gamepads" and anchor apple generic and certificate leaf[...]` — stable across
rebuilds, so the grant sticks. Verify with:

```sh
codesign -d -r- build/Sunshine.app | tail -1
# identifier-based  -> grants survive rebuilds
# cdhash H"..."     -> grants will break on the next build
```

If you build unsigned anyway, run `tccutil reset ScreenCapture` after every rebuild and re-grant. Expect it.

### Why these flags exist
All three of these are required on macOS. Omitting any of them produces a confusing error that does not name the real cause:

| Flag | Without it you get | Why |
|---|---|---|
| `-DSUNSHINE_ENABLE_TRAY=OFF` | `Could not determine the Qt version used by the tray target` | The tray needs Qt; this fork is a streaming host, not a menu-bar app. |
| `-DBUILD_TESTS=OFF` | `udev not found`, or `googletest/... does not contain a CMakeLists.txt` | `BUILD_TESTS` defaults to **on**. The test target calls `find_package(Udev 255)` — a **Linux-only** library — and needs the nested googletest submodule. Neither exists on macOS, so configuring fails before it ever reaches the actual build. |
| ICU linker path | `ld: library 'icudata' not found` | Boost.Locale statically links ICU, and Homebrew's `icu4c` is keg-only so it is not on the default linker path. |

If you hit `udev not found`, you are almost certainly missing `-DBUILD_TESTS=OFF`. It is not a Linux-only project
problem — it is macOS trying to configure a Linux test dependency.

To build the upstream test suite instead (needs googletest plus a Linux target), leave `BUILD_TESTS` on and drop
`-DSUNSHINE_ENABLE_TRAY` accordingly. This fork's own component tests do not need any of that — see below.


### Component tests

The bridge builds and tests without Sunshine, OJD, or a gamepad:

```sh
cd third-party/nexus-ojd
cmake -S . -B build && cmake --build build
./build/ojd_client_test
```

The suite covers hashing, JSON rendering, reply parsing, button and axis mapping, handshake behavior, and rumble
forwarding against a fake endpoint.

## macOS gamepad changes

This fork adds a macOS virtual gamepad path for Moonlight controller input. Key areas include:

```
third-party/nexus-ojd/                    OJD endpoint client, input mapping, and rumble routing
src/platform/virtualhid_input.cpp         route controller state and feedback to OJD/Sunshine
src/input.cpp                             recognise the configured OJD gamepad backend
src/config.{h,cpp}                        socket/token settings; redact the token from logs
cmake/ and CMakeLists.txt                 build integration for the OJD client
src_assets/.../Inputs.vue                 Web UI for OJD settings
```

Upstream's `gamepad_driver` policy, the ViGEmBus path and the libvirtualhid path are untouched. Without OJD
configured, behaviour is identical to upstream.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| No pad appears, log says `No gamepad input is available` | `gamepad_driver` is `none`, or `ojd_socket_path`/`ojd_token` are unset. Sunshine drops packets before any backend. |
| Build fails: `udev not found` | Missing `-DBUILD_TESTS=OFF`. The test target wants udev 255, a Linux-only library. See [Why these flags exist](#why-these-flags-exist). |
| Build fails: `googletest ... does not contain a CMakeLists.txt` | Same cause — the nested test submodule is absent. Add `-DBUILD_TESTS=OFF`, or run `git submodule update --init --recursive`. |
| Build fails: `Could not determine the Qt version` | Missing `-DSUNSHINE_ENABLE_TRAY=OFF`. |
| Build fails: `ld: library 'icudata' not found` | Add `-DCMAKE_EXE_LINKER_FLAGS="-L/opt/homebrew/opt/icu4c@79/lib"`; Homebrew's ICU is keg-only. |
| `Input Monitoring denied` from OJD | Grant Input Monitoring and Accessibility to `/Applications/VirtualHIDBroker.app` / OpenJoystickDriver in System Settings → Privacy & Security. |
| Pad appears, then vanishes after ~2 s | OJD's feed idle timeout. The bridge sends keep-alives; if it persists, the client stopped sending frames — check the Moonlight connection. |
| Works, then stops after a reboot | The socket path is under `$TMPDIR` and changed. Re-read `ojd --json access status` and update `ojd_socket_path`. |
| Config page saves lose the OJD settings | Fixed in this fork, but on older builds the UI's save rewrites the whole file. Re-add both keys by hand. |
| Rumble does nothing | The game must send a HID rumble report to the virtual pad. Check that the OJD version is compatible and that the rumble callback is reaching Sunshine. |
| OJD reports an unsupported API version | This bridge only supports `openjoystickdriver/v1alpha2`; use OJD 0.6.0-alpha.2 until newer API support is added. |
| Pads stop working after rebuilding Sunshine | macOS TCC keys screen-recording grants by bundle ID *plus* signing identity. An ad-hoc rebuild looks like a new app. `tccutil reset ScreenCapture`, then re-grant. |

## Limits

- **OJD API version is pinned to alpha v2.** This integration sends `openjoystickdriver/v1alpha2` and is verified
  with OJD `0.6.0-alpha.2`. Newer OJD releases use `v1alpha5`; update the endpoint client before upgrading.
- **Rumble forwarding is implemented.** Main motors, trigger motors, and stop commands are routed back through the
  correct Sunshine feedback queue. Unit tests cover the fake-endpoint flow; full Sunshine/OJD hardware validation
  is still needed. Games must also emit rumble output reports.
- **Four pads maximum.** OJD serves 4 virtual gamepads per endpoint client. For a 5-player session, one player uses a
  controller attached to the host.
- **No motion, touchpad or battery.** OJD chooses the virtual device profile; Sunshine's controller arrival metadata
  is not forwarded.
- **`GameControllerCompatible` persona only.** The current integration does not expose a choice of OJD persona.
- **Concurrent clients are unproven.** Four pads work; four simultaneous Moonlight sessions have not been exercised.

## Why not just disable SIP?

Because it does not work, and it is not necessary.

Measured on a real machine: signing a binary with the restricted entitlement and launching it returns `Killed: 9`
from AMFI **even after** `csrutil disable`, because SIP and AMFI are separate layers. Disabling AMFI additionally
requires `amfi_get_out_of_my_way=1`, and on Apple silicon that means downgrading boot policy to Permissive with
`bputil -a` — a permanent, system-wide reduction in security, which the tool itself warns can render a Mac
unbootable.

Re-signing OJD's own app with a different certificate fails the same way: the entitlement is bound to *their* team
ID. There is no path to "just sign it yourself."

Driving OJD's documented endpoint avoids all of it. `csrutil status` stays `enabled` and `boot-args` stays empty.

## Credits

- **[LizardByte/Sunshine](https://github.com/LizardByte/Sunshine)** — the host this forks. GPL-3.0.
- **[OpenJoystickDriver](https://gitlab.com/xte/openjoystickdriver/OpenJoystickDriver)** — the notarized virtual-HID
  broker and its endpoint SDK.
- **[moonlight-stream](https://github.com/moonlight-stream)** — the client protocol, and Moonlight for iOS.

Upstream's original README is preserved as [README.upstream.md](README.upstream.md). Component notes for another
engineer: [COLLABORATION.md](third-party/nexus-ojd/COLLABORATION.md) and
[INTEGRATION.md](third-party/nexus-ojd/INTEGRATION.md).

## License

GPL-3.0-or-later, inherited from Sunshine. The `third-party/nexus-ojd` component is distributed under the same terms.

OpenJoystickDriver is licensed separately; check the terms for the specific compatible release. This fork talks to it
over its documented local API and does not include its source.

*Sunshine* is a LizardByte project. This fork is not affiliated with or endorsed by LizardByte. No paid license, no
Apple developer account and no OJD license are distributed here.
