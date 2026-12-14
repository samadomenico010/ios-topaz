# SLA-L02 bring-up notes

This branch carries the Huawei Y6 Pro 2017 (SLA-L02 / MSM8917) adaptation of ios-topaz.

- Boot path: the stock 32-bit aboot has no `fastboot boot` command, so an `lk2nd`
  secondary bootloader is installed once into the `boot` partition; all XNU-stage
  experiments are RAM-only through lk2nd's `fastboot boot`.
- Kernel: xnu-8796 (macOS 13.5) built by `.github/workflows/xnu.yml`, machine config SWEET.
- Donor userland: iPhone X iOS 12.4.1 (16G102).

Keep device dumps, serial numbers and Apple artifacts out of git. The active handover
lives outside this repository at `/media/domy/File/hackios-sla/handover/HANDOVER.md`.
