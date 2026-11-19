#include "boot_services.hpp"
#include "loaded_image.hpp"
#include "types.hpp"
#include "uefi.hpp"

extern "C" EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
) {
    EFI_BOOT_SERVICES *boot_services = SystemTable->BootServices;
    VOID *protocol_interface = nullptr;

    EFI_STATUS status = boot_services->OpenProtocol(
        ImageHandle,
        &EFI_LOADED_IMAGE_PROTOCOL_GUID,
        &protocol_interface,
        ImageHandle,
        nullptr,
        EFI_OPEN_PROTOCOL_GET_PROTOCOL
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    EFI_LOADED_IMAGE_PROTOCOL *loaded_image = 
        static_cast<EFI_LOADED_IMAGE_PROTOCOL*>(protocol_interface);

    return EFI_SUCCESS;
}