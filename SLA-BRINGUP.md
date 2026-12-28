# SLA-L02 bring-up notes

This branch carries the Huawei Y6 Pro 2017 (SLA-L02 / MSM8917) adaptation of ios-topaz.

- Boot path: the stock 32-bit aboot has no `fastboot boot` command, so an `lk2nd`
  secondary bootloader is installed in the `boot` partition; all XNU-stage
  experiments are RAM-only through lk2nd's `fastboot boot`. The SLA lk2nd fork is
  `samadomenico010/lk2nd` branch `sla-l02` (device tree + L10/L16 touch power rails).
- Kernel: xnu-8796 (macOS 13.5), machine config SWEET, TOPAZ_4K=1, SLA_GIC_V2=1.
- Donor userland: iPhone X iOS 12.4.1 (16G102), HFSX root on eMMC `userdata`.
- Current state: SpringBoard/backboardd/UIKit reach the lock screen; touch/HID hand-off,
  auto-lock display race, display geometry and daemon crashes remain open.

Keep device dumps, serial numbers, IMEI and Apple artifacts out of git. The active
handover lives outside this repository in the project's `handover/HANDOVER.md`.
