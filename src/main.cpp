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

    EFI_FILE_PROTOCOL *root_directory = nullptr;

    status = simple_file_system->OpenVolume(
        simple_file_system,
        &root_directory
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    EFI_FILE_PROTOCOL *kernel_file = nullptr;
    CHAR16 kernel_path[] = {
        '\\', 'k', 'e', 'r', 'n', 'e', 'l', '.', 'e', 'l', 'f', '\0'
    };

    status = root_directory->Open(
        root_directory,
        &kernel_file,
        kernel_path,
        EFI_FILE_MODE_READ,
        0
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    UINTN file_size = 0;

    status = kernel_file->GetInfo(
        kernel_file,
        &EFI_FILE_INFO_ID,
        &file_size,
        nullptr
    );

    if (status != EFI_BUFFER_TOO_SMALL) {
        return status;
    }

    VOID *file_info_buffer = nullptr;

    status = boot_services->AllocatePool(
        EFI_MEMORY_TYPE::EfiLoaderData,
        file_size,
        &file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }
    
    status = kernel_file->GetInfo(
        kernel_file,
        &EFI_FILE_INFO_ID,
        &file_size,
        file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    EFI_FILE_INFO *file_info = 
        static_cast<EFI_FILE_INFO*>(file_info_buffer);

    UINT64 bytes_read = file_info->FileSize;
    UINTN kernel_size = static_cast<UINTN>(bytes_read);

    status = boot_services->FreePool(
        file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    VOID *buffer = nullptr;

    status = boot_services->AllocatePool(
        EFI_MEMORY_TYPE::EfiLoaderData,
        kernel_size,
        &buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    status = kernel_file->Read(
        kernel_file,
        &kernel_size,
        buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    return EFI_SUCCESS;
}