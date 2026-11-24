#pragma once
#include <cstdint>

#define EFIAPI __attribute__((ms_abi))

using INT32 = std::int32_t;
using INT16 = std::int16_t;
using UINTN = std::uintptr_t;
using UINT64 = std::uint64_t;
using UINT32 = std::uint32_t;
using UINT16 = std::uint16_t;
using UINT8 = std::uint8_t;
using CHAR16 = char16_t;
using BOOLEAN = std::uint8_t;
using VOID = void;

using EFI_STATUS = UINTN;
using EFI_HANDLE = VOID *;
using EFI_EVENT = VOID *;
using EFI_VIRTUAL_ADDRESS = UINT64;
using EFI_PHYSICAL_ADDRESS = UINT64;
using EFI_TPL = UINTN;

using Elf64_Addr = UINT64;
using Elf64_Half = UINT16;
using Elf64_Word = UINT32;
using Elf64_Off = UINT64;
using Elf64_Xword = UINT64;

const EFI_STATUS EFI_SUCCESS = 0;
const EFI_STATUS EFI_ERROR_MASK = UINT64{1} << 63;
const EFI_STATUS EFI_LOAD_ERROR = EFI_ERROR_MASK | 1;
const EFI_STATUS EFI_INVALID_PARAMETER = EFI_ERROR_MASK | 2;
const EFI_STATUS EFI_UNSUPPORTED = EFI_ERROR_MASK | 3;
const EFI_STATUS EFI_BUFFER_TOO_SMALL = EFI_ERROR_MASK | 5;