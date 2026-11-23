#pragma once
#include "types.hpp"

const UINTN EI_NIDENT = 16;
const Elf64_Word PT_LOAD = 1;
const Elf64_Word PF_X = 0x1;

struct ELF64_EHDR {
    UINT8 e_ident[EI_NIDENT];
    Elf64_Half e_type;
    Elf64_Half e_machine;
    Elf64_Word e_version;
    Elf64_Addr e_entry;
    Elf64_Off e_phoff;
    Elf64_Off e_shoff;
    Elf64_Word e_flags;
    Elf64_Half e_ehsize;
    Elf64_Half e_phentsize;
    Elf64_Half e_phnum;
    Elf64_Half e_shentsize;
    Elf64_Half e_shnum;
    Elf64_Half e_shstrndx;
};

struct ELF64_PHDR {
    Elf64_Word p_type;
    Elf64_Word p_flags;
    Elf64_Off p_offset;
    Elf64_Addr p_vaddr;
    Elf64_Addr p_paddr;
    Elf64_Xword p_filesz;
    Elf64_Xword p_memsz;
    Elf64_Xword p_align;
};

struct LoadedSegment {
    EFI_PHYSICAL_ADDRESS physical_base;
    EFI_PHYSICAL_ADDRESS physical_address;
    UINTN page_count;
    Elf64_Addr virtual_address;
    Elf64_Xword file_size;
    Elf64_Xword memory_size;
    Elf64_Word flags;
};