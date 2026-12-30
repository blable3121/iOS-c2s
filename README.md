# iOS 27 on the Galaxy Note20 Ultra

iOS 27.2 running by itself on a Samsung Galaxy Note20 Ultra 5G (SM-N986B, code name `c2s`, Exynos 990): from the phone's own
storage, drawn by its Mali-G77 through Metal, at 120 Hz, Liquid Glass included.

It is not a theme, a launcher or an emulator. The phone starts Apple's open source kernel, XNU, with drivers written for this
hardware, and that kernel starts iOS in place of Android.

> [!WARNING]
> This is an experiment, not a product. Installing it **erases Android and everything in the phone's internal storage**. The phone
> can crash, freeze or get hot. Do not use it as your only phone.

> [!NOTE]
> There is nothing of Apple's, Samsung's or Broadcom's in this repository: no iOS, no firmware, no ready image. You make those on your
> own machine from files you have. The project is not made or supported by any of them.

[What works](#what-works) · [How it works](#how-it-works) · [Build and run](#build-and-run) · [Another phone](#another-phone) ·
[Where things are](#where-things-are) · [Questions](#questions) · [Credits](#credits)

## What works

"Works" means seen on the phone. The full table, with drivers and boot arguments:
[arch/arm64/boot/dts/c2s/README.md](arch/arm64/boot/dts/c2s/README.md).

| | Part | State |
| --- | --- | --- |
| ✅ | Start, storage | From the phone's own storage and boot partition, with no computer and no cable |
| ✅ | Screen, GPU | 120 Hz, Metal, Liquid Glass, playing video |
| ✅ | Touch, buttons, rotation, compass | |
| ✅ | Wi-Fi | Joins saved networks by itself |
| ✅ | Sound | Speakers and USB-C headphones |
| ✅ | Battery, charging, flashlight | From a wall charger or a computer's port |
| ✅ | Passcode | |
| ✅ | Installing applications | Decrypted `.ipa` files, on the phone or from a computer |
| 🟡 | Cameras | The front one and the three back ones give a picture, but **its quality is bad for now and it looks off**. Recording video may not work at all. Changing to the wide or the zoom one can fail |
| 🟡 | S Pen | An Apple Pencil to iOS. Lines can have small gaps |
| 🟡 | Face ID | The normal front camera, with no depth: **a photograph may fool it**. It misses a good face at times |
| 🟡 | Sileo and tweaks | Tweaks load into SpringBoard and Settings. Other applications were not tried |
| ✅ | Vibration | The motor works. `samples/vibration-test` is a small application to try it with |
| 🟡 | Bluetooth, microphone | They start. Not tried enough to say more |
| ✅ | AirDrop | Files go both ways with a Galaxy's Quick Share. After sending, the phone can go on showing "Sending" though the file has arrived |
| ❌ | App Store | It opens, and downloads nothing |
| ❌ | Calls, mobile data, NFC, fingerprint reader | Nothing written |

✅ works · 🟡 works with limits, or not tried enough · 🔧 in work · ❌ does not work

## How it works

```mermaid
flowchart LR
    A[Samsung's bootloader] --> B[UEFI<br>Mu-Silicium]
    B --> C[Loader]
    C --> D[XNU kernel<br>Darwin 27 + our drivers]
    D --> E[iOS 27.2<br>+ small libraries]
    E --> F[Metal driver<br>for the Mali-G77]
    F --> D
```

1. **The loader** starts from the boot partition, shows a picture and starts the kernel. Over USB it speaks fastboot, so a
   kernel can be tried without writing it to the phone, and the log comes back the same way.
2. **The kernel** is Apple's `xnu-12377.121.6` with [HakiOS](Documentation/hakios.md)' patches and ours. Each part of the phone has a
   driver in [`drivers/`](drivers), and everything is off until its boot argument asks for it.
3. **iOS** is the 27.2 system (24B119) you bring. Small libraries, loaded into a few of its programs, answer where an iPhone's own chip
   would: [`components/`](components) and [`userland/`](userland).
4. **The graphics driver** writes the Mali's own jobs from Metal, with no Vulkan in between, and uses Mesa's shader compiler:
   [`graphics/mali/`](graphics/mali/README.md), and [how it is kept fast](arch/arm64/boot/dts/c2s/GPU.md).

The processor has no pointer authentication, which iOS 27's programs expect. Our own libraries are built without it and the
kernel takes care of Apple's as their pages come in ([kernel/patches](kernel/patches/README.md)).

## Build and run

This is for people who are at home with a Linux shell, fastboot and the risk of an unusable phone. There is no installer.

You need a Linux machine (WSL does), your own copy of iOS 27.2, and the firmware and calibration read from your own phone. The commands
are in [exynos990.md](Documentation/exynos990.md#building), and what each build needs is in [building.md](Documentation/building.md). In short:

| Step | With |
| --- | --- |
| 1. The kernel | `kernel/assemble.sh`, `kernel/build.sh` |
| 2. The libraries for iOS | `darwin/userland/inj26.sh` |
| 3. The Metal driver | `darwin/userland/mali.sh` |
| 4. The small image | `darwin/userland/root26-darwin.sh` |
| 5. The loader | `arch/arm64/boot/build.sh`, `mkpayload.py`, `mkboot.py` |
| 6. A first run over USB | `fastboot stage`, `fastboot oem run` |

Keep a way back before you begin: Samsung's firmware for download mode, and a recovery that starts.

Most of the drivers have tests that need no phone: `make check` runs them all, `workbench/run.sh NAME` one.

## Another phone

**Another Exynos 990** (S20, S20+, S20 Ultra, Note20): start with [Documentation/exynos990.md](Documentation/exynos990.md). It says which
code belongs to the chip and which to this one phone, and **what can hurt yours if you leave it as it is**: the block numbers of the
storage, the battery's limits and the pins. None of these phones has been tried yet.

**Only the GPU driver**: [the same page](Documentation/exynos990.md#only-the-gpu) says what it needs from a kernel.

**A Qualcomm phone**: that is HakiOS' own ground. See [its readme](Documentation/hakios.md) and
[porting.md](Documentation/porting.md).

## Where things are

| Directory | What |
| --- | --- |
| [`arch/arm64/boot/dts/c2s/`](arch/arm64/boot/dts/c2s) | This phone: its board files, its state, its GPU |
| [`drivers/board/`](drivers/board), [`drivers/iokit/`](drivers/iokit) | The drivers. The Exynos 990's begin with `exynos_`; the GPU's is `mali.c` |
| [`graphics/mali/`](graphics/mali) | The Metal driver and its shader compiler |
| [`components/`](components) | What is added to iOS: camera, Face ID, pen, sound, passcode, tweaks, the installer |
| [`userland/`](userland), [`darwin/`](darwin) | The libraries put into iOS' programs, and what builds the images |
| [`arch/arm64/boot/`](arch/arm64/boot) | The loader and the UEFI build |
| [`kernel/`](kernel) | Apple's release, the patches to it and the build |
| [`fs/`](fs), [`crypto/`](crypto), [`security/`](security) | APFS, the kernel's cryptography, the code signing replacement |
| [`workbench/`](workbench), [`tools/`](tools) | Tests that need no phone, and tools |
| [`Documentation/`](Documentation/README.md) | Everything else. [Every boot argument](Documentation/boot-args.md), [when something is wrong](Documentation/troubleshooting.md) |

The branches:

| Branch | What |
| --- | --- |
| `main` | iOS 27 on the Note20 Ultra: this |
| `ios16` | Jesvi-iOS, iOS 16.5 on the Galaxy S20s, as it was when this repository was forked from it |
| `c2s-port` | The first port: iOS 16.5 on the Note20 Ultra |

## Questions

**Can I have a ready image?** No. It would hold Apple's system and files that belong to one single phone.

**Can I go back to Android?** Yes, with Samsung's firmware or a ROM of your choice. What was in the internal storage is gone.

**Does it need a computer to start?** No, once the boot partition holds the kernel. While you work on it, starting over USB is quicker.

**Why is the first start slow?** Shaders are compiled once and then kept.

**Is Face ID safe?** Not like an iPhone's. It compares pictures from a normal camera. Do not rely on it to protect anything.

## Contributing

Bring a log and say which phone it was. Nothing of Apple's, of a phone maker's or of one single phone (firmware, calibration, addresses,
identity) may be in a commit: `tools/check-publishable.sh` looks for it. The rest is in [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel): the kernel, the loader and most of what this stands on. Its
  developers are named in [its readme](Documentation/hakios.md#developers).
- [Jesvi-iOS](https://github.com/jesvi-eulah/Jesvi-iOS): iOS 16.5 on the Galaxy S20s, and the first knowledge of this chip.
- [ios-hyper](https://github.com/melvincarroz/ios-hyper) and [UniXNU](https://github.com/UniXNU/UniXNU): Face ID's engine, AirDrop's link,
  kernel patches and many fixes.
- Scion: the Mali Metal driver this one began as.
- [Mesa](https://www.mesa3d.org) and its Panfrost developers: the shader compiler. abhay-byte: its quicker register allocation
  ([panvk-g99-jm](https://github.com/Noysz/panvk-g99-jm)).
- [Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium): UEFI on this phone.
- [nexmon](https://github.com/seemoo-lab/nexmon): facts about the Wi-Fi chip.

What was taken from whom, file by file: [NOTICE.md](NOTICE.md).

## Licence

Our work is MIT ([LICENSES/preferred/MIT](LICENSES/preferred/MIT)). What extends Apple's kernel and what came from HakiOS is APSL 2.0
([LICENSES/other/APSL-2.0](LICENSES/other/APSL-2.0)). Some files keep a licence of their own; [NOTICE.md](NOTICE.md) lists them.

iOS, iPhone, Face ID, AirDrop, Metal and Apple Pencil are trademarks of Apple Inc. Galaxy and S Pen are trademarks of Samsung. This
project belongs to neither.
