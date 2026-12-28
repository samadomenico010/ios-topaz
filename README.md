# ios-topaz (SLA-L02 port)

**Running Apple's open-source XNU kernel and an iPhone X iOS 12.4.1 userland on the Huawei Y6 Pro 2017 (SLA-L02, Snapdragon 425 / MSM8917).**

This repository is a fork of [MakrSas/ios-topaz](https://github.com/MakrSas/ios-topaz) (XNU on a Redmi Note 12 4G), itself a port of [dipa-studio/ios-sweet](https://github.com/dipa-studio/ios-sweet). The SLA-L02 work lives on the `sla-bringup` branch (the default branch carries the same README).

> **Status (2026-12-28): iOS 12.4.1 userland boots to the lock screen on the SLA-L02, but it is not a usable phone yet.**
> SpringBoard, backboardd and UIKit run from an HFSX root on eMMC `userdata`; display output, hardware keys and most of the kernel bring-up work. Touch detection, the HID user-client hand-off, the display-off/auto-lock race, daemon crashes and GPU/Wi-Fi bring-up are still open. See [Status](#status).

> Experimental. Nothing here is a usable phone OS. Apple's firmware, iOS images and Huawei firmware are **not** in this repository and never will be. It contains only patches against Apple's open-source XNU, our own code and tooling.

## Why this is hard on this phone

| | SLA-L02 (this port) | topaz (upstream) |
| --- | --- | --- |
| SoC | MSM8917, 4× Cortex-A53 @ 1.4 GHz, one cluster | SM6225, Silver + Gold clusters |
| Architecture | ARMv8.0, 4K translation granule | ARMv8.0, Gold cores with 16K granule |
| Interrupt controller | **GICv2** (`qcom,msm-qgic2`, GICD `0xb000000`, GICC `0xb002000`) | GICv3 |
| RAM | ~1.7 GiB usable of 2 GB | 4 GiB |
| Storage | **eMMC** (SDCC1, `sdhci@7824900`) | UFS |
| Display | 720×1280 24bpp RGB888, splash framebuffer at `0x90000000` | 1080×2400 |
| Touch | Goodix GT917D on bit-banged I2C3 (GPIO10/11, reset GPIO64, IRQ GPIO65) | FocalTech |
| Boot chain | **32-bit (AArch32) end to end**, no `boot:` in stock fastboot | AArch64 ABL with `fastboot boot` |

### The 32-bit boot chain and lk2nd

The stock chain (`sbl1` → `tz` → replacement aboot → 32-bit zImage) cannot enter AArch64, and the replacement aboot has no `boot:` command. The port uses [`lk2nd`](https://github.com/samadomenico010/lk2nd/tree/sla-l02) (fork of `msm8916-mainline/lk2nd`), packed as the `boot` image, which provides `fastboot boot` and the 32→64-bit TrustZone handover.

- `lk2nd` is flashed to `boot` and restored with the known-good LineageOS `boot.img` if needed.
- Every XNU experiment after that is RAM-only (`fastboot boot out/shim-boot.img`).
- The original aboot is never replaced or restored, and the bootloader is never re-locked.
- The SLA-L02 additions live in `samadomenico010/lk2nd` branch `sla-l02`: device tree `msm8917-huawei-sla.dts` (`qcom,msm-id = <303 0>`, `qcom,board-id = <0x1fb0 0>` = 8112, compatible `huawei,sla`) and RPM votes for the Goodix touch rails L10 (2.8 V) and L16 (1.8 V) in `target_ldo_ctrl()`.

## Status

| Step | State |
| --- | --- |
| lk2nd for the SLA (board-id 8112), LineageOS 14.1 boot image restorable | Done |
| Shim boots from lk2nd via `fastboot boot`, 32→64-bit handover | Done |
| XNU-8796 (4K pages, Cortex-A53, GICv2, virtual timer, workqueue parallelism) | Done |
| Early framebuffer console, fault screen, E5 log tail in `userdata` | Done |
| eMMC SDCC1 polling driver, GPT probe, read/write | Done |
| HFSX iOS 12.4.1 root mounted read-write on `userdata` | Done (3,900 MiB trimmed root or grown 10,297 MiB root) |
| launchd, xpcproxy, backboardd, SpringBoard, UIKit, mediaserverd | Running |
| SpringBoard reaches the lock screen (Apple logo + lock UI) | Done, with a display-off/auto-lock race |
| Goodix GT917D touch driver (bit-bang I2C, reset, ID/touch reads) | Implemented; PMIC touch rails enabled by lk2nd; hardware probe/UI hand-off still open |
| Hardware keys (vol+/vol−/power via TLMM GPIO91 + PM8937 PON) | Driver works; events go to SweetHID with 0 clients |
| Wi-Fi (WCNSS), GPU (Adreno 308), audio, camera, Bluetooth, cellular, sensors | Not started / not working |
| All four CPUs | Only CPU0 enabled (`cpus=1`); secondary PSCI bring-up open |

### Current known issues

- **Touch hand-off:** the kernel driver reads the Goodix chip through bit-banged GPIO I2C, and `SweetHIDTouch` / `SweetHIDButtons` publish `IOHIDEventService`s, but backboardd/iOS 12 has not opened them (`SWEET HID ... (0 clients)`). The L10/L16 touch rails were previously off under XNU and are now voted on by the SLA lk2nd fork.
- **Display-off / auto-lock race:** `sweetfb_stayon=1` ignores `RequestPowerChange(0)` in the kernel, but backboardd/CoreAnimation still stops presenting at auto-lock; if this fires before the first lock-screen swap the screen stays on the Apple logo. A SpringBoard/rootfs preference or hook is needed.
- **Display geometry:** the lock-screen image has been reported cropped/off-centre; panel/UIKit scale and `SweetFramebuffer` presentation still need checking.
- **Daemon crashes:** `libxpc _xpc_get_type` SIGSEGV (mediaserverd/UserEventAgent/routined), CommCenter/Telephony and `ndoagent` crash loops, launchd EBADF assertions.
- **iOS compatibility shims:** `old_spawn_args=1`, `reply_port_semantics=0`, `allow_legacy_mach_msg=1`, `unentitled_ios_sim_launch=1`, `-no_sigsys`, `task_exc_guard_default=0`, `x=rd=md0`, `launchd_unsecure_cache=1`, `ignition_level=1`, `sweetaccel=0`, `ipc_control_port_options=0`, `slafault=2`.
- **Rootfs additions:** migration bypass (`LastSystemVersion=16G102`), UIKit status-bar provider override (`_UIStatusBarVisualProvider_LegacyPhone`), SpringBoard wrapper + `libredwood-sb12.dylib` (activation/setup suppression and `_isDeveloperDevice` hook), mediaserverd wrapper + `libredwood-nowarm.dylib`.
- `tools/mkadt-sla.py` in local development also carries the SLA CPU `qcom,kryo470` compatible and 1.7 GiB DRAM sizing; Apple donor artifacts and device dumps are kept outside git.

## How it boots

```
stock sbl1 / tz / rpm / replacement aboot  (32-bit)
  -> lk2nd (boot partition, SLA DTS + touch PMIC rails)
     -> fastboot boot shim-boot.img        (legacy v0 boot image with QCDT, RAM only)
        -> shim (AArch64): early 24bpp console, MMU, boot_args, payload behind _end
           -> XNU Mach-O + iPhone X ADT + boot-args
              -> GICv2, SDCC1 eMMC, HFSX root on userdata
                 -> launchd -> SpringBoard/backboardd -> lock screen
```

Boot image parameters: base `0x80000000`, page 2048, kernel offset `0x8000`, ramdisk offset `0x01000000`, tags offset `0x100`, kernel `physBase` `0x94000000`, DRAM `0x94000000..0xffffefff`.

## How to build it

You need an SLA-L02 with the bootloader state above, a Linux PC with `adb`/`fastboot`, `aarch64-linux-gnu-gcc`, `gcc-arm-none-eabi`, and macOS for the XNU build. **Back up the boot partition and learn the restore path first.**

### 1. lk2nd

```sh
git clone -b sla-l02 https://github.com/samadomenico010/lk2nd.git
cd lk2nd
make -j4 TOOLCHAIN_PREFIX=arm-none-eabi- lk2nd-msm8952 \
    LK2ND_ADTBS="msm8917-huawei-sla.dtb" LK2ND_COMPATIBLE="huawei,sla"
fastboot flash boot build-lk2nd-msm8952/lk2nd.img
```

`build-lk2nd-msm8952/lk2nd.img` is ~294 KB. The SLA-L02 `boot` partition is `0x4f80000` bytes; do not flash a padded 80 MiB dump.

### 2. Kernel

The kernel is `xnu-8796.141.3` built with [blacktop/darwin-xnu-build](https://github.com/blacktop/darwin-xnu-build) using the `sla-bringup` patch series (`xnu/patches/`), `machine_config=SWEET`, `kernel_config=DEVELOPMENT`, `TOPAZ_4K=1`, `SLA_GIC_V2=1`, `-mcpu=cortex-a53`. Use the GitHub Actions workflow or the local macOS build script with the same environment:

```sh
gh workflow run xnu.yml -R samadomenico010/ios-topaz --ref sla-bringup \
    -f macos_version=13.5 -f kernel_config=DEVELOPMENT -f machine_config=SWEET -f keep_going=true
gh run download RUN_ID -R samadomenico010/ios-topaz -n xnu-kernel -D out/xnu
```

The workflow guard fails if any critical SLA patch (`0140`–`0156`, `0951`–`0995`) is skipped.

### 3. Device tree, payload and shim image

Take the iPhone X (`d22ap`) device tree from an iOS 12.4.1 IPSW yourself (Apple's file, never commit it), then:

```sh
SLA_D22AP_ADT=path/to/d22ap.adt python3 tools/mkadt-sla.py out/sla.adt
python3 tools/mkpayload.py out/xnu/kernel.development.sweet out/sla.adt out/payload.bin \
    --cmdline 'debug=0xc serial=3 cpus=1 keepsyms=1 -enable_kprintf_spam -noprogress slafault=2 sweetcpufreq=0 sweetbattery=0 rd=mmcroot0 ignition_level=1 launchd_unsecure_cache=1 unentitled_ios_sim_launch=1 allow_legacy_mach_msg=1 -no_sigsys reply_port_semantics=0 old_spawn_args=1 task_exc_guard_default=0 x=rd=md0 wdt=-1 mmcrw=1 rootrw=1 sweetfb_stayon=1 mmclogsecs=5 sweetsample=backboardd,SpringBoard,launchd,xpcproxy,profiled sweetiolog=backboardd,SpringBoard,launchd sweetbusy=20 sweetaccel=0 ipc_control_port_options=0'
SLA_QCDT=path/to/sla-qcdt.img \
MKBOOTIMG="python3 path/to/lk2nd/lk2nd/scripts/mkbootimg" \
shim/build.sh out/payload.bin          # legacy v0 header + QCDT, CPU physBase 0x94000000
fastboot boot out/shim-boot.img
```

The QCDT must describe msm-id 303 / board-id 0x1fb0; lk2nd rejects images without it (`dtb not found`). Do not commit the donor ADT, IPSW contents, device dumps, serials or the built rootfs.

### iOS root filesystem

The rootfs is a case-sensitive HFSX volume built from the iPhone X 12.4.1 `rootfs.dmg`, trimmed to stay below 4 GiB for TWRP 3.2.1's 32-bit `dd`, then written to the `userdata` partition (this wipes Android `/data`). On-boot journal replay, system migration bypass and SpringBoard/mediaserverd injections are done offline on the HFS image (guestfish + small raw block writer under TWRP).

### Recovery

- Normal power-on reaches lk2nd fastboot; `fastboot boot <LineageOS boot.img>` returns to LineageOS without flashing.
- Restore LineageOS boot image: `fastboot flash boot <known-good-LOS-boot.img>; fastboot reboot`.
- TWRP: Volume Up + Power. EDL (`edl.py` + SLA firehose) is the last resort.
- Never `fastboot oem lock`, never restore the original aboot, never flash Kirin/hi6250 images or SLA-L22 dump contents.
- Do not write to TWRP's SPMI debugfs `data` file (it can drop the phone to `05c6:9006`).

## Repository layout

| Path | What |
| --- | --- |
| `shim/` | Bare-metal AArch64 shim: console, MMU, boot_args, payload loader (SLA values, legacy v0 boot image) |
| `xnu/patches/` | XNU patch series applied in order: upstream `0001`–`0139` then the SLA series through `0995` |
| `tools/mkadt-sla.py` | Device-tree generator for the SLA (4 A53 CPUs, GICv2, framebuffer, 1.7 GiB DRAM) |
| `tools/mkpayload.py` | Packs kernel + ADT + boot-args into the shim payload |
| `tools/sweet-log-pull.sh`, `tools/sweet-log.py` | Pull/decode the persistent console log from `userdata` |
| `.github/workflows/xnu.yml` | Kernel build workflow and critical-patch guard |
| `SLA-BRINGUP.md` | Short bring-up notes |
| `xnu/README.md` | XNU build notes |

`HANDOVER.md` with the detailed engineering log is kept outside this repository; Apple artifacts, device dumps and personal data are never committed.

## Hardware facts (SLA-L02)

- Huawei Y6 Pro 2017 / P9 Lite Mini, Snapdragon 425 (MSM8917; stock reports `msm8937`), 2 GB RAM (~1.7 GiB usable), 16 GB eMMC.
- 4× Cortex-A53, one cluster, PSCI 1.0 over `smc`; MPIDR boot CPU `0x80000100`.
- GICv2: GICD `0xb000000`, GICC `0xb002000`; virtual timer PPI 20; IMEM restart reason at `0x860065c`.
- eMMC: SDCC1 host `0x7824900`, core `0x7824000`, 8-bit HS 50 MHz, GCC at `0x1800000`.
- Reserved memory: `modem 0x86800000+0x5000000`, `adsp 0x8b800000+0x1100000`, `wcnss 0x8c900000+0x700000`, `srecorder 0x8f100000+0x400000`, `splash 0x90000000+0x1400000`, `tzapp 0x92300000+0x1900000`.
- Panel: 720×1280, 24bpp packed RGB888, stride 2160, continuous splash at `0x90000000`.
- Touch: Goodix GT917D (`0x5d`/`0x14`), I2C3 bit-banged on SDA GPIO10 / SCL GPIO11, reset GPIO64, IRQ GPIO65; supplies PM8917 LDO10 (2.8 V) + LDO16 (1.8 V).
- Keys: volume up TLMM GPIO91; power/resin PM8937 PON (SPMI SID0, peripheral 0x08).
- USB IDs: `18d1:4ee7` LineageOS adb, `18d1:d00d` lk2nd fastboot, `05c6:9008` EDL, `05c6:9006` reset/download state.

## Credits

Based on [MakrSas/ios-topaz](https://github.com/MakrSas/ios-topaz) and [dipa-studio/ios-sweet](https://github.com/dipa-studio/ios-sweet). Also built on:

- [HackiOS](https://github.com/oosexgang/hakios-xnu-kernel) by OOSEX GANG (see [CREDITS.md](CREDITS.md));
- [vaduur/ios-kugo](https://github.com/vaduur/ios-kugo) — eMMC driver, 4K Cortex-A53 MMU fixes and GICv2 reference;
- [msm8916-mainline/lk2nd](https://github.com/msm8916-mainline/lk2nd) and the SLA fork [samadomenico010/lk2nd](https://github.com/samadomenico010/lk2nd/tree/sla-l02);
- [leh0726/y2q-iOS12](https://github.com/leh0726/y2q-iOS12) — iOS 12.4.1 on xnu-8796 reference;
- [blacktop/darwin-xnu-build](https://github.com/blacktop/darwin-xnu-build) and Apple's open-source XNU releases.

iOS itself is Apple's and is not distributed here.
