# ios-topaz (SLA-L02 port)

**Bringing up Apple's open-source XNU kernel on the Huawei Y6 Pro 2017 (SLA-L02, Snapdragon 425 / MSM8917), a phone Huawei no longer supports.**

The long-term goal is to boot an iPhone X **iOS 12.4.1** userland on this phone with `xnu-8796`. This repository is a fork of [MakrSas/ios-topaz](https://github.com/MakrSas/ios-topaz) (XNU on a Redmi Note 12 4G), which is itself a port of [dipa-studio/ios-sweet](https://github.com/dipa-studio/ios-sweet). The SLA-L02 work lives on the `sla-bringup` branch.

> **Status (2026-12-19): early kernel bring-up. It does not boot iOS.**
> XNU starts on the phone, gets through the MMU enable and runs its early console, and a source-level fault screen now draws a readable fault on the display. Storage, a root filesystem, launchd and the GUI are not reached yet. See [Status](#status) for the evidence.

> Experimental. Nothing here is a usable phone OS. Apple's firmware, iOS images and Huawei firmware are **not** in this repository and never will be. It contains only patches against Apple's open-source XNU, our own code and tooling.

## Why this is hard on this phone

This is a much older and smaller device than the ones the upstream projects target.

| | SLA-L02 (this port) | topaz (upstream) |
| --- | --- | --- |
| SoC | MSM8917, 4× Cortex-A53 @ 1.4 GHz, one cluster | SM6225, Silver + Gold clusters |
| Architecture | ARMv8.0, 4K translation granule | ARMv8.0, Gold cores with 16K granule |
| Interrupt controller | **GICv2** (`qcom,msm-qgic2`, GICD `0xb000000`, GICC `0xb002000`) | GICv3 |
| RAM | ~1.9 GiB | 4 GiB |
| Storage | **eMMC** (SDCC1, `sdhci@7824900`) | UFS |
| Display | 720×1280, splash framebuffer at `0x90000000` | 1080×2400 |
| Boot chain | **32-bit (AArch32) end to end**, no `boot:` in fastboot | AArch64 ABL with `fastboot boot` |

Upstream XNU has no GICv2 support in the configuration this tree builds, so the GICv2 interrupt path (`0144-sla-gicv2.patch`) is written here. It is intended to be device-independent, so it can be reused for other legacy ARM phones with a GICv2.

### The 32-bit boot chain and lk2nd

The stock chain (`sbl1` → `tz` → replacement aboot → 32-bit zImage) cannot enter AArch64 by itself, and the replacement aboot has no `boot:` command. The port therefore uses [`lk2nd`](https://github.com/msm8916-mainline/lk2nd), a secondary bootloader packed as the `boot` image. It provides `fastboot boot` and does the 32→64-bit handover through TrustZone.

- `lk2nd` is flashed to `boot` **once**, and only after a restore path was verified.
- Every XNU experiment after that is RAM-only (`fastboot boot`). No other partition is written.
- The original aboot is never replaced or restored, and the bootloader is never re-locked.
- The SLA needs its own lk2nd build: board-id `0x1fb0` (8112), msm-id 303, compatible `huawei,sla`. `aboot` selects the SLA-L22 device tree on this phone.

## Status

Evidence below comes from phone boots, QEMU reproductions and a TrustZone reset-reason readback.

| Step | State |
| --- | --- |
| lk2nd for the SLA (board-id 8112), flashed once, LineageOS 14.1 restorable | Done |
| Shim boots from lk2nd via `fastboot boot` | Done |
| XNU reaches `start_first_cpu` and enables the MMU | Done (needed the fixes below) |
| XNU early console (SWEET EARLY marks 1–20, "kprintf startup complete") | Done |
| Readable fault screen on hardware (`0150`, `slafault=1`) | Done |
| Reading the actual fault (ESR / ELR / FAR) and fixing it | **In progress** |
| eMMC read-only block driver | Ported, not yet exercised on a live kernel |
| HFS+ root, launchd, backboardd / SpringBoard | Not reached |
| Touch, Wi-Fi, GPU, audio | Not started |

### Bugs found so far

Each of these silently killed the boot until it was found.

| Problem | Cause | Fix |
| --- | --- | --- |
| XNU dies before its console | `start.s` touched `ICC_SRE_EL2` (GICv3-only) | `0144` guards it and adds a GICv2 MMIO path |
| Hang right after MMU enable | The framebuffer move to `0x90000000` overwrote L1[2] of the bootstrap page tables, unmapping the running physical PC | Page-table fix (`0151`) |
| Early console shows nothing after the MMU turns on | Early framebuffer alias still pointed at topaz's `0x5c000000` | Alias PA changed to `0x90000000` (confirmed on hardware) |
| Exceptions never reach XNU's handlers | VBAR used before it was a kernel virtual address | KVA VBAR (`0151`) |
| `cpu_id <= ml_get_max_cpu_number()` assertion | ADT CPU `reg` was `0..3`, but the MPIDR XNU expects here is `0x100 + core` | `tools/mkadt-sla.py` emits `reg = 0x100+core`, cluster-id 1 |
| Phone resets with no text | TrustZone fatal EL1 exception (`TZ-FAT-EL1-SPEL1-ERR`, IMEM `0x23`), **not** the watchdog | Fault screen (`0150`) so the fault is visible before the reset |

A booted image once carried a stale ADT, so always check the embedded ADT hash when packing a payload.

## What does not work

- No iOS userland, no filesystem mount, no GUI.
- No Wi-Fi (WCNSS "pronto"), touch (Goodix), GPU (Adreno 308), audio, camera, Bluetooth, cellular or sensors.
- Only one CPU is enabled (`cpus=1`).
- Framebuffer pixel format handling is not settled (fbcon vs the 24bpp panel buffer).
- Security is off, as in the upstream ports.
- The donor device tree currently comes from iPhone X **iOS 16.7.16**. An iOS 12.4.1 device tree still needs to be extracted.

## How it boots

```
stock sbl1 / tz / rpm / replacement aboot  (32-bit)
  -> lk2nd (flashed as the boot image)       fastboot with `boot:`
     -> fastboot boot shim-boot.img          (legacy v0 boot image, RAM only)
        -> shim (AArch64): console, MMU, boot_args, payload behind _end
           -> XNU Mach-O + Apple Device Tree (ADT) + boot-args
              -> early console, fault screen   <- current frontier
                 -> eMMC driver -> HFS+ root -> launchd (not reached yet)
```

Boot image parameters: base `0x80000000`, page size 2048, kernel offset `0x8000`, ramdisk `0x01000000`, tags `0x100`. Kernel `physBase` is `0x94000000`, above every Qualcomm carve-out (the highest ends at `0x93d00000`).

## How to build it

You need an SLA-L02 with the bootloader state described above, a Linux PC with `adb`/`fastboot`, `aarch64-linux-gnu-gcc`, `gcc-arm-none-eabi` and a GitHub account for the kernel build. **Back up everything first.** Learn the restore path (below) before you flash anything.

### 1. lk2nd (one time)

Use upstream `msm8916-mainline/lk2nd` with an SLA device tree (`msm8917-huawei-sla.dts`, `qcom,board-id = <0x1fb0 0>`):

```sh
make -j4 TOOLCHAIN_PREFIX=arm-none-eabi- lk2nd-msm8952 \
    LK2ND_ADTBS="msm8917-huawei-sla.dtb" LK2ND_COMPATIBLE="huawei,sla"
```

Rehearse restoring your normal boot image before flashing `lk2nd.img` to `boot`.

### 2. Kernel

The kernel builds on GitHub's macOS runners with [blacktop/darwin-xnu-build](https://github.com/blacktop/darwin-xnu-build). Dispatch the workflow on the `sla-bringup` branch; the SLA series sets `SLA_GIC_V2=1` and builds with `-mcpu=cortex-a53`:

```sh
gh workflow run xnu.yml -R YOU/ios-topaz --ref sla-bringup
gh run download RUN_ID -R YOU/ios-topaz -n xnu-kernel -D xnu/out
```

### 3. Device tree, payload and boot image

Take the iPhone X (`d22ap`) device tree from a donor IPSW yourself (Apple's file, never commit it), then:

```sh
SLA_D22AP_ADT=path/to/d22ap.adt python3 tools/mkadt-sla.py out/sla.adt
python3 tools/mkpayload.py xnu/out/kernel.development.sweet out/sla.adt out/payload.bin \
    --cmdline 'debug=0xc serial=3 cpus=1 keepsyms=1 -enable_kprintf_spam -noprogress slafault=1'
shim/build.sh out/payload.bin          # uses lk2nd's mkbootimg, legacy v0 header
fastboot boot out/shim-boot.img
```

`slafault=1` enables the fault screen. If the phone resets with nothing on screen, see the TrustZone reset-reason note above.

### Recovery

- lk2nd **is** the boot image, so a normal power-on reaches lk2nd's fastboot. Hold Volume Down + Power instead and you get the *stock* aboot fastboot, which has no `boot:` command.
- `fastboot boot <your LineageOS boot.img>` from lk2nd returns the phone to your OS without flashing.
- TWRP: Volume Up + Power. EDL tooling is the last resort.
- Never `fastboot oem lock`, never restore the original aboot, never flash Kirin/hi6250 images.

## Roadmap

1. Read the ESR / ELR / FAR from the fault screen, resolve ELR with the kernel symbol map and fix the fault.
2. Get XNU past early boot with a quiet, correct console (fix fbcon vs 24bpp).
3. Mount HFS+ from eMMC read-only (`vince_mmc.c`, ported from [ios-kugo](https://github.com/vaduur/ios-kugo)). Writes stay off until the driver is proven, because enabling them early can corrupt the GPT.
4. Start launchd with the iOS 12.4.1 donor userland (needs a matching ADT).
5. Display, then Goodix touch, then Wi-Fi.
6. Enable all four cores (PSCI `CPU_ON`, PSCI 1.0 over `smc`, is present on this firmware).
7. A persistent console for post-reset diagnosis, for example a RAM record in the `srecorder` region.

## Repository layout

| Path | What |
| --- | --- |
| `shim/` | Bare-metal AArch64 shim: console, MMU, boot_args, payload loader (SLA values, legacy v0 boot image) |
| `xnu/patches/` | XNU patch series applied in order by CI: upstream `0001–0139`, then the SLA series |
| `tools/mkadt-sla.py` | Device tree generator for the SLA (4 A53 CPUs, GICv2, framebuffer) |
| `tools/mkpayload.py` | Packs kernel + ADT + boot-args into the shim payload |
| `.github/workflows/xnu.yml` | Kernel CI build |
| `docs/TOPAZ.md` | The previous README, describing the upstream Redmi Note 12 4G port |
| `HANDOVER.md` | Detailed engineering log for the SLA port |

## SLA kernel patches

| # | What |
| --- | --- |
| 0140, 0142 | 4K pages instead of 16K; early console for 4K |
| 0143 | Early console on the SLA 24bpp splash framebuffer |
| 0144 | GICv2: `pe_fiq.c` GICD/GICC init, `sleh.c` IAR/EOI path, `start.s` guard for `ICC_SRE_EL2` |
| 0145 | Read-only eMMC root driver (SDHCI, GPT lookup by name) ported from ios-kugo |
| 0146–0148 | On-screen stage markers used to locate the failure |
| 0149 | 4K / Cortex-A53 MMU fixes (invalid SCTLR bits, bootstrap table shift, VBAR) |
| 0150 | Source-level fault screen (`slafault=1`) |
| 0151 | Page-table overwrite, alias PA and KVA VBAR fixes |

## Hardware facts (SLA-L02)

- Huawei Y6 Pro 2017 / P9 Lite Mini, Snapdragon 425 (MSM8917; Huawei reports `msm8937`), 2 GB RAM (~1.9 GiB usable), 16 GB eMMC.
- 4× Cortex-A53, one cluster, PSCI 1.0 over `smc`.
- GICv2: GICD `0xb000000`, GICC `0xb002000`. IMEM restart reason at `0x860065c`.
- eMMC: SDCC1 host `0x7824900`, core `0x7824000`, 8-bit bus, GCC at `0x1800000`.
- Reserved memory: `modem 0x86800000+0x5000000`, `adsp 0x8b800000+0x1100000`, `wcnss 0x8c900000+0x700000`, `srecorder 0x8f100000+0x400000`, `splash 0x90000000+0x1400000`, `tzapp 0x92300000+0x1900000`.
- Panel: 720×1280, continuous splash at `0x90000000`.
- USB IDs: `18d1:4ee7` LineageOS adb, `18d1:d00d` lk2nd fastboot, `05c6:9008` EDL.

## Credits

Based on [MakrSas/ios-topaz](https://github.com/MakrSas/ios-topaz) and [dipa-studio/ios-sweet](https://github.com/dipa-studio/ios-sweet), which did the hard part: XNU on a Qualcomm phone with an iPhone X userland. Also built on:

- [HackiOS](https://github.com/oosexgang/hackios-xnu-kernel) by OOSEX GANG (see [CREDITS.md](CREDITS.md) for what is used and under which licence);
- [vaduur/ios-kugo](https://github.com/vaduur/ios-kugo), the source of the eMMC driver and the 4K Cortex-A53 MMU fixes;
- [msm8916-mainline/lk2nd](https://github.com/msm8916-mainline/lk2nd);
- [leh0726/y2q-iOS12](https://github.com/leh0726/y2q-iOS12), the reference for running an iOS 12.4.1 userland on the 8796 kernel;
- [blacktop/darwin-xnu-build](https://github.com/blacktop/darwin-xnu-build) and Apple's open-source XNU releases.

iOS itself is Apple's and is not distributed here.
