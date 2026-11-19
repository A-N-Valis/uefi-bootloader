#pragma once
#include <cstdint>

#define EFIAPI __attribute__((ms_abi))

using INT32 = std::int32_t;
using UINTN = std::uintptr_t;
using UINT64 = std::uint64_t;
using UINT32 = std::uint32_t;
using UINT16 = std::uint16_t;
using CHAR16 = char16_t;
using BOOLEAN = std::uint8_t;

using EFI_STATUS = UINTN;
using EFI_HANDLE = void *;
using EFI_EVENT = void *;