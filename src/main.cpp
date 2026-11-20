#include "boot_services.hpp"
#include "elf.hpp"
#include "loaded_image.hpp"
#include "simple_file_system.hpp"
#include "types.hpp"
#include "uefi.hpp"

extern "C" EFI_STATUS EFIAPI efi_main(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable
) {
    // Retrieve loaded image protocol using image handle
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
    
    // Retrieve simple file system protocol using device handle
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

    // Open filesystem root directory
    EFI_FILE_PROTOCOL *root_directory = nullptr;

    status = simple_file_system->OpenVolume(
        simple_file_system,
        &root_directory
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    // Open kernel file in read mode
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

    // Retrieve buffer size for EFI_FILE_INFO
    UINTN file_info_size = 0;
    status = kernel_file->GetInfo(
        kernel_file,
        &EFI_FILE_INFO_ID,
        &file_info_size,
        nullptr
    );

    if (status != EFI_BUFFER_TOO_SMALL) {
        return status;
    }

    VOID *file_info_buffer = nullptr;

    // Allocate memory for file info
    status = boot_services->AllocatePool(
        EFI_MEMORY_TYPE::EfiLoaderData,
        file_info_size,
        &file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }
    
    // Retrieve file info into allocated memory
    status = kernel_file->GetInfo(
        kernel_file,
        &EFI_FILE_INFO_ID,
        &file_info_size,
        file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    EFI_FILE_INFO *file_info = 
        static_cast<EFI_FILE_INFO*>(file_info_buffer);

    // Obtain kernel file size
    UINT64 kernel_file_size = file_info->FileSize;
    UINTN kernel_size = static_cast<UINTN>(kernel_file_size);

    // Release file info buffer
    status = boot_services->FreePool(
        file_info_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    // Allocate memory for kernel file
    VOID *kernel_buffer = nullptr;
    status = boot_services->AllocatePool(
        EFI_MEMORY_TYPE::EfiLoaderData,
        kernel_size,
        &kernel_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    // Read kernel file into allocated memory
    status = kernel_file->Read(
        kernel_file,
        &kernel_size,
        kernel_buffer
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    // Validate Elf header
    ELF64_EHDR *elf_header = static_cast<ELF64_EHDR*>(kernel_buffer);

    if (kernel_size < sizeof(ELF64_EHDR) ||
        elf_header->e_ident[0] != 0x7f ||
        elf_header->e_ident[1] != 'E' ||
        elf_header->e_ident[2] != 'L' ||
        elf_header->e_ident[3] != 'F' ||
        elf_header->e_ident[4] != 2 ||
        elf_header->e_ident[5] != 1 ||
        elf_header->e_ident[6] != 1 ||
        elf_header->e_type != 2 ||
        elf_header->e_machine != 62 ||
        elf_header->e_version != 1 ||
        elf_header->e_ehsize != sizeof(ELF64_EHDR)
    ) {
        return EFI_LOAD_ERROR;
    }
   
    // Validate program header
    UINT64 phdr_size = static_cast<UINT64>(
        elf_header->e_phnum
    ) * elf_header->e_phentsize;

    if (elf_header->e_phoff >= kernel_size ||
        elf_header->e_phentsize != sizeof(ELF64_PHDR) ||
        elf_header->e_phnum == 0 ||
        phdr_size > kernel_size - elf_header->e_phoff
    ) {
        return EFI_LOAD_ERROR;
    }

    return EFI_SUCCESS;
}