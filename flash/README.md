The firmware the web flasher installs. GitHub Actions builds these from `firmware/` on every change:

- `tidbit.bin` - everything (bootloader, partitions and the app) in one file, written at 0x0. The flasher uses this.
- `tidbit-update.bin` - just the app, for **Update firmware** on Tidbit's own web page.
- `tidbit2.bin` - Tidbit 2 (Waveshare ESP32-P4 7" touch board): everything in one file, written at 0x0 (the P4's bootloader sits at 0x2000 inside it).
- `tidbit2-update.bin` - just Tidbit 2's app, for **Update firmware** on its web page.
