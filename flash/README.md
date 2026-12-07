The firmware the web flasher installs. GitHub Actions builds these from `firmware/` on every change:

- `tidbit.bin` - everything (bootloader, partitions and the app) in one file, written at 0x0. The flasher uses this.
- `tidbit-update.bin` - just the app, for **Update firmware** on Tidbit's own web page.
