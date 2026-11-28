#include "boot_services.hpp"
#include <cstring>
#include "types.hpp"

const UINT64 PAGE_PRESENT = UINT64{1} << 0;
const UINT64 PAGE_WRITABLE = UINT64{1} << 1;
const UINT64 PAGE_LARGE = UINT64{1} << 7;

EFI_STATUS allocate_page_table(
    EFI_BOOT_SERVICES *boot_services,
    EFI_PHYSICAL_ADDRESS *page_table
) {
    EFI_STATUS status = boot_services->AllocatePages(
        EFI_ALLOCATE_TYPE::AllocateAnyPages,
        EFI_MEMORY_TYPE::EfiLoaderData,
        1,
        page_table
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    boot_services->SetMem(
        reinterpret_cast<VOID*>(*page_table),
        4096,
        0
    );

    return EFI_SUCCESS;
}

EFI_STATUS map_page(
    EFI_BOOT_SERVICES *boot_services,
    EFI_PHYSICAL_ADDRESS pml4,
    EFI_PHYSICAL_ADDRESS physical_address,
    EFI_VIRTUAL_ADDRESS virtual_address,
    UINT8 max_phy_addr
) {
    if (((pml4 | physical_address | virtual_address) & 0xfff) != 0) {
        return EFI_INVALID_PARAMETER;
    }

    if (max_phy_addr < 12 || max_phy_addr > 52) {
        return EFI_INVALID_PARAMETER;
    }

    UINT64 upper_bits = virtual_address >> 47;
    if (upper_bits != 0 && upper_bits != 0x1ffff) {
        return EFI_INVALID_PARAMETER;
    }

    UINT64 address_mask = ((UINT64{1} << max_phy_addr) - 1) & ~UINT64{0xfff};

    if (((pml4 | physical_address) & ~address_mask) != 0) {
        return EFI_INVALID_PARAMETER;
    }

    UINTN indexes[4] = {
        static_cast<UINTN>((virtual_address >> 39) & 0x1ff),
        static_cast<UINTN>((virtual_address >> 30) & 0x1ff),
        static_cast<UINTN>((virtual_address >> 21) & 0x1ff),
        static_cast<UINTN>((virtual_address >> 12) & 0x1ff)
    };

    UINT64 *table = reinterpret_cast<UINT64*>(pml4);

    for (UINTN level = 0; level < 3; level++) {
        UINT64 &entry = table[indexes[level]];

        if ((entry & PAGE_PRESENT) == 0) {
            EFI_PHYSICAL_ADDRESS next_table = 0;
            EFI_STATUS status = allocate_page_table(
                boot_services,
                &next_table
            );

            if (status != EFI_SUCCESS) {
                return status;
            }

            entry = next_table | PAGE_PRESENT | PAGE_WRITABLE;
        } else if ((entry & PAGE_LARGE) != 0) {
            return EFI_LOAD_ERROR;
        }

        table = reinterpret_cast<UINT64*>(entry & address_mask);
    }

    UINT64 &entry = table[indexes[3]];
    if ((entry & PAGE_PRESENT) != 0) {
        if ((entry & address_mask) != physical_address) {
            return EFI_LOAD_ERROR;
        }

        return EFI_SUCCESS;
    }

    entry = physical_address | PAGE_PRESENT | PAGE_WRITABLE;

    return EFI_SUCCESS;
}