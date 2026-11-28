#include "boot_services.hpp"
#include <cpuid.h>
#include "elf.hpp"
#include "loaded_image.hpp"
#include "paging.hpp"
#include "simple_file_system.hpp"
#include "types.hpp"
#include "uefi.hpp"

const UINT64 PAGE_SIZE = 4096;
const UINTN STACK_PAGES = 4;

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

    // Validate PT_LOAD segments
    bool valid_entry_point = false;

    UINT8 *buffer = static_cast<UINT8*>(kernel_buffer);
    for (UINTN i = 0; i < elf_header->e_phnum; i++) {
        Elf64_Off offset = elf_header->e_phoff + (i * elf_header->e_phentsize);
        ELF64_PHDR *program_header = reinterpret_cast<ELF64_PHDR*>(buffer + offset);

        if (program_header->p_type != PT_LOAD) {
            continue;
        }

        if (program_header->p_filesz > program_header->p_memsz) {
            return EFI_LOAD_ERROR;
        }
        
        if (program_header->p_offset > kernel_size ||
            program_header->p_filesz > kernel_size - program_header->p_offset) {
                return EFI_LOAD_ERROR;
        }

        if ((program_header->p_vaddr % PAGE_SIZE) !=
            (program_header->p_offset % PAGE_SIZE)) {
                return EFI_LOAD_ERROR;
        }

        UINT64 alignment = program_header->p_align;

        if (alignment > 1) {
            if ((alignment & (alignment - 1)) != 0) {
                return EFI_LOAD_ERROR;
            }

            if ((program_header->p_vaddr % alignment) != 
                (program_header->p_offset % alignment)) {
                    return EFI_LOAD_ERROR;
            }
        }

        if ((program_header->p_flags & PF_X) != 0 && 
            program_header->p_filesz != 0 &&
            elf_header->e_entry >= program_header->p_vaddr) {
                if (elf_header->e_entry - program_header->p_vaddr < program_header->p_filesz) {
                    valid_entry_point = true;
                }
        }
    }

    if (!valid_entry_point) {
        return EFI_LOAD_ERROR;
    }

    // Get max_phy_addr
    UINT32 eax = 0, ebx = 0, ecx = 0, edx = 0;
    if(!__get_cpuid(0x80000008U, &eax, &ebx, &ecx, &edx)) {
        return EFI_UNSUPPORTED;
    }

    UINT8 max_phy_addr = static_cast<UINT8>(eax & 0xff);

    // Load PT_LOAD segments into memory
    EFI_PHYSICAL_ADDRESS pml4 = 0;
    status = allocate_page_table(boot_services, &pml4);

    if (status != EFI_SUCCESS) {
        return status;
    }

    for (UINTN i = 0; i < elf_header->e_phnum; i++) {
        Elf64_Off offset = elf_header->e_phoff + (i * elf_header->e_phentsize);
        ELF64_PHDR *program_header = reinterpret_cast<ELF64_PHDR*>(buffer + offset);

        if (program_header->p_type != PT_LOAD) {
            continue;
        }

        UINT64 page_offset = program_header->p_vaddr % PAGE_SIZE;
        UINT64 total_size = page_offset + program_header->p_memsz;
        UINTN pages = (total_size + PAGE_SIZE - 1) / PAGE_SIZE;

        EFI_PHYSICAL_ADDRESS physical_base = 0;

        status = boot_services->AllocatePages(
            EFI_ALLOCATE_TYPE::AllocateAnyPages,
            EFI_MEMORY_TYPE::EfiLoaderData,
            pages,
            &physical_base
        );

        if (status != EFI_SUCCESS) {
            return status;
        }

        UINT8 *physical_start = reinterpret_cast<UINT8*>(
            physical_base + page_offset
        );

        boot_services->SetMem(
            reinterpret_cast<VOID*>(physical_base),
            pages * PAGE_SIZE,
            0
        );

        boot_services->CopyMem(
            physical_start,
            buffer + program_header->p_offset,
            program_header->p_filesz
        );

        EFI_VIRTUAL_ADDRESS virtual_base = program_header->p_vaddr - page_offset;
        for (UINTN page = 0; page < pages; page++) {
            UINT64 offset = page * PAGE_SIZE;

            status = map_page(
                boot_services,
                pml4,
                physical_base + offset,
                virtual_base + offset,
                max_phy_addr
            );

            if (status != EFI_SUCCESS) {
                return status;
            }
        }
    }

    // Identity map bootloader image
    EFI_PHYSICAL_ADDRESS image_base = reinterpret_cast<UINT64>(loaded_image->ImageBase);
    UINT64 image_size = loaded_image->ImageSize;

    if (image_size == 0) {
        return EFI_LOAD_ERROR;
    }

    EFI_PHYSICAL_ADDRESS image_start = image_base - (image_base % PAGE_SIZE);
    UINT64 total_size = image_size + (image_base % PAGE_SIZE);
    UINTN image_pages = (total_size + PAGE_SIZE - 1) / PAGE_SIZE;

    for (UINTN page = 0; page < image_pages; page++) {
        EFI_PHYSICAL_ADDRESS address = image_start + page * PAGE_SIZE;
        
        status = map_page(
            boot_services,
            pml4,
            address,
            address,
            max_phy_addr
        );

        if (status != EFI_SUCCESS) {
            return status;
        }
    }

    // Identity map stack
    EFI_PHYSICAL_ADDRESS stack_base = 0;

    status = boot_services->AllocatePages(
        EFI_ALLOCATE_TYPE::AllocateAnyPages,
        EFI_MEMORY_TYPE::EfiLoaderData,
        STACK_PAGES,
        &stack_base
    );

    if (status != EFI_SUCCESS) {
        return status;
    }

    for (UINTN page = 0; page < STACK_PAGES; page++) {
        EFI_PHYSICAL_ADDRESS address = stack_base + page * PAGE_SIZE;

        status = map_page(
            boot_services,
            pml4,
            address,
            address,
            max_phy_addr
        );

        if (status != EFI_SUCCESS) {
            return status;
        }
    }

    EFI_VIRTUAL_ADDRESS stack_top = stack_base + STACK_PAGES * PAGE_SIZE;

    // Retrieve memory map
    UINTN memory_map_size = 0;
    UINTN memory_map_capacity = 0;
    UINTN map_key = 0;
    UINTN descriptor_size = 0;
    UINT32 descriptor_version = 0;
    VOID *void_memory_map = nullptr;

    status = boot_services->GetMemoryMap(
        &memory_map_size,
        nullptr,
        &map_key,
        &descriptor_size,
        &descriptor_version
    );

    if (status != EFI_BUFFER_TOO_SMALL) {
        return status;
    }

    while (status == EFI_BUFFER_TOO_SMALL) {
        memory_map_size += 2 * descriptor_size;
        memory_map_capacity = memory_map_size;

        if (void_memory_map != nullptr) {
            status = boot_services->FreePool(
                void_memory_map
            );

            if (status != EFI_SUCCESS) {
                return status;
            }
        }

        status = boot_services->AllocatePool(
            EFI_MEMORY_TYPE::EfiLoaderData,
            memory_map_size,
            &void_memory_map
        );

        if (status != EFI_SUCCESS) {
            return status;
        }

        EFI_MEMORY_DESCRIPTOR *memory_map = 
            static_cast<EFI_MEMORY_DESCRIPTOR*>(void_memory_map);

        status = boot_services->GetMemoryMap(
            &memory_map_size,
            memory_map,
            &map_key,
            &descriptor_size,
            &descriptor_version
        );
    }

    if (status != EFI_SUCCESS) {
        return status;
    }

    if (descriptor_version != EFI_MEMORY_DESCRIPTOR_VERSION) {
        return EFI_LOAD_ERROR;
    }

    // Exit boot services
    EFI_MEMORY_DESCRIPTOR *memory_map = 
        static_cast<EFI_MEMORY_DESCRIPTOR*>(void_memory_map);

    while (true) {
        status = boot_services->ExitBootServices(
            ImageHandle,
            map_key
        );

        if (status == EFI_SUCCESS) {
            break;
        }

        if (status != EFI_INVALID_PARAMETER) {
            return status;
        }

        memory_map_size = memory_map_capacity;
        status = boot_services->GetMemoryMap(
            &memory_map_size,
            memory_map,
            &map_key,
            &descriptor_size,
            &descriptor_version
        );

        if (status != EFI_SUCCESS) {
            return status;
        }
    }

    // switch CR3 and RSP and jump to ELF entry point
    EFI_VIRTUAL_ADDRESS kernel_entry = elf_header->e_entry;

    asm volatile (
        "cli\n"
        "cld\n"
        "mov %%cr4, %%rax\n"
        "btrq $7, %%rax\n"
        "mov %%rax, %%cr4\n"
        "mov %0, %%rsp\n"
        "mov %1, %%cr3\n"
        "jmp *%2"
        :
        : "r"(stack_top),
          "r"(pml4),
          "r"(kernel_entry)
        : "rax", "cc", "memory"
    );

    __builtin_unreachable();
}