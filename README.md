# UEFI Bootloader

A minimal x86-64 UEFI bootloader. It loads an ELF64 executable, sets up four-level paging, exits UEFI boot services and jumps to the ELF entry point.

## Run

```bash
make run
```