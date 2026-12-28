# XNU for the Huawei Y6 Pro 2017 (SLA-L02)

This directory holds the patch series for building **xnu-8796.141.3** (macOS 13.5 / iOS 16 generation) for the SLA-L02 with `SWEET` machine config and the SLA kernel patches.

- Built with [blacktop/darwin-xnu-build](https://github.com/blacktop/darwin-xnu-build) (MIT), pinned in `.github/workflows/xnu.yml`.
- Build settings: `MACOS_VERSION=13.5`, `kernel_config=DEVELOPMENT`, `machine_config=SWEET`, `TOPAZ_4K=1`, `SLA_GIC_V2=1`, `OTHER_CFLAGS="-mkernel -nostdinc -Wno-packed -mcpu=cortex-a53"`.
- Output: `kernel.development.sweet` (Mach-O arm64, `__TEXT vmaddr=0xfffffff007004000`) and `SHA256SUMS`, uploaded as the `xnu-kernel` artifact.
- `patches/*.patch` are copied into the build script's patch directory and applied in sorted order with `git apply`. Shell staging scripts (e.g. `0145-stage-sla-mmc.sh`) run before patches. The workflow guard fails the build if any critical SLA patch is skipped.

## Building

GitHub Actions:

```sh
gh workflow run xnu.yml -R samadomenico010/ios-topaz --ref sla-bringup \
    -f macos_version=13.5 -f kernel_config=DEVELOPMENT -f machine_config=SWEET -f keep_going=true
gh run download RUN_ID -R samadomenico010/ios-topaz -n xnu-kernel -D xnu/out
```

Local macOS Sequoia builds use the same `darwin-xnu-build` steps and the same environment; the result goes to `/media/domy/unc/kernel.development.sweet` for packing on the Linux side.

## SLA patch series highlights

Upstream patches `0001`–`0139` are followed by the SLA-specific series:

| Patches | Purpose |
| --- | --- |
| `0140`, `0142`, `0143` | 4K pages (no 16K granule on A53), early 24bpp console for the SLA 720×1280 panel |
| `0144`, `0156`, `0953` | GICv2 distributor/CPU-interface init, timer PPI 20, SGIR IPIs, distributed init gate |
| `0145`, `0959`, `0960`, `0961`, `0976`, `0978`, `0981` | SDCC1/eMMC polling driver, root hook, status checkpoints, CMD24/25 writes, persistent SWEETLOG ring |
| `0149`, `0151`, `0958`, `0983` | Bootstrap/4K MMU fixes, L1 table lookup, FB alias as 4K L3 PTEs, KVA VBAR, alias PA `0x90000000` |
| `0150`, `0963`, `0965`, `0966`, `0967`, `0970`, `0971`, `0974` | On-screen fault screen, mount/exec/breakpoint diagnostics, skipping recoverable copyio/VM faults, full panic text |
| `0153`–`0156`, `0951`, `0991`–`0995` | Persistent status rows, IOKit/CPU markers, workqueue parallelism, SLA keys, Goodix GT917D bit-bang touch driver, PMIC LDO read-only diagnostics |
| `0962`, `0964`, `0968`, `0969`, `0972`, `0973`, `0975`, `0980`, `0987`–`0990` | iOS 12.4.1 compatibility: root status, read-only HFS journal skip, old shared-region/spawn/spawnattr ABIs, legacy mach_msg, coalition efficiency, sandbox bootstrap checks, iOS 12 IOSurface/SwapEnd ABI |

The L10/L16 touch power rails are **not** enabled from XNU: direct SPMI writes to the RPM-owned regulator peripherals reset the phone during early boot. They are enabled via RPM by the SLA lk2nd fork (`samadomenico010/lk2nd`, branch `sla-l02`) in `target_ldo_ctrl()`.

> Do not commit Apple donor device trees, IPSW extracts, device dumps, serials, IMEI or built rootfs images. `tools/mkadt-sla.py` is kept with local-only SLA changes outside the public tree as needed.
