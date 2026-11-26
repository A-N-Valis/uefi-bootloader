#pragma once
#include "boot_services.hpp"
#include "types.hpp"

EFI_STATUS allocate_page_table(
    EFI_BOOT_SERVICES *boot_services,
    EFI_PHYSICAL_ADDRESS *page_table
);

EFI_STATUS map_page(
    EFI_BOOT_SERVICES *boot_services,
    EFI_PHYSICAL_ADDRESS pml4,
    EFI_PHYSICAL_ADDRESS physical_address,
    EFI_VIRTUAL_ADDRESS virtual_address,
    UINT8 max_phy_addr
);