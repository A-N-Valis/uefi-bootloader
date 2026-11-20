#include "boot_services.hpp"
#include "loaded_image.hpp"
#include "simple_file_system.hpp"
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
    
    protocol_interface = nullptr;

    status = boot_services->OpenProtocol(
        loaded_image->DeviceHandle,
        &EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID,
        &protocol_interface,
        ImageHandle,
        nullptr,
        EFI_OPEN_PROTOCOL_GET_PROTOCOL
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *simple_file_system = 
        static_cast<EFI_SIMPLE_FILE_SYSTEM_PROTOCOL*>(protocol_interface);

    return EFI_SUCCESS;
}