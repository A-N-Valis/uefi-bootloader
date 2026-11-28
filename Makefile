CXX := clang++
OVMF ?= /usr/share/qemu/OVMF.fd
ESP := build/esp
EFI := $(ESP)/EFI/BOOT/BOOTX64.EFI
ELF := $(ESP)/kernel.elf

CXXFLAGS := -std=c++23 -ffreestanding -fpie -mno-red-zone \
			-fno-stack-protector -fno-exceptions -fno-ident

.PHONY: run clean

$(EFI): src/main.cpp src/paging.cpp $(wildcard include/*.hpp) Makefile
		mkdir -p $(@D)
		cd build && $(CXX) $(CXXFLAGS) -I../include -c ../src/*.cpp
		$(LD) -m i386pep --subsystem 10 -e efi_main \
		-o $@ build/main.o build/paging.o

$(ELF): Makefile
	mkdir -p $(@D)
	printf '%s\n' '.text' '.global _start' \
	    '_start: cld' \
	    '    lea message(%rip), %rsi' \
	    '1:  lodsb' \
	    '    test %al, %al' \
	    '    jz 2f' \
	    '    outb %al, $$0xe9' \
	    '    jmp 1b' \
	    '2:  cli' \
	    '3:  hlt' \
	    '    jmp 3b' \
	    'message: .asciz "ELF entry reached.\n"' \
	    | $(AS) --64 -o build/entry.o
	$(LD) -m elf_x86_64 -e _start -o $@ build/entry.o

run: $(EFI) $(ELF)
	qemu-system-x86_64 -bios "$(OVMF)" \
	-drive format=raw,file=fat:rw:$(ESP) -debugcon stdio

clean:
	rm -rf -- build