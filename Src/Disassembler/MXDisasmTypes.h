#pragma once

#include "../MXMhsX.h"

#include <cstdint>
#include <string>
#include <vector>


namespace mx {

	// == Enumerations.
	/** Sizes of the fixed-size arrays in the disassembler structures. */
	enum MX_DIS_LIMITS : uint32_t {
		MX_DL_MAX_BYTES												= 32,					/**< The most bytes stored for one instruction (or one VLIW packet/bundle). */
		MX_DL_MAX_PREFIXES											= 16,					/**< The most prefixes recorded for one instruction. */
		MX_DL_MAX_OPERANDS											= 8,					/**< The most operands (explicit and implicit) of one instruction. */
		MX_DL_MAX_REGISTERS											= 32,					/**< The most registers recorded as read, and as written, by one instruction. */
		MX_DL_MAX_FIELDS											= 16,					/**< The most encoding fields recorded for one instruction. */
		MX_DL_MAX_TARGETS											= 4,					/**< The most control-flow destinations recorded for one instruction. */
		MX_DL_MAX_FIXUPS											= 4,					/**< The most relocatable spans recorded for one instruction. */
		MX_DL_MAX_BACK												= 128,					/**< The most instructions CDisassemblerBase::Backward() steps back. */
	};

	/** Special values. */
	enum MX_DIS_VALUES : uint32_t {
		MX_DV_NO_REGISTER											= UINT32_MAX,			/**< MX_DIS_REGISTER::ui32Id of "no register". */
		MX_DV_NO_OPERAND											= 0xFF,					/**< "No operand" in the 8-bit operand-index fields. */
		MX_DV_UNKNOWN												= UINT32_MAX,			/**< An unknown 32-bit quantity. */
	};

	/**
	 * Instruction sets.  Each value is a distinct decoding (a CPU whose instructions differ in encoding gets its own value); differences
	 *	that only change behavior (such as a CPU model with fewer instructions) are given to the decoder in MX_DIS_CONTEXT::ui32Model and
	 *	MX_DIS_CONTEXT::ui64Extensions.
	 **/
	enum MX_DIS_ARCHITECTURE : uint32_t {
		MX_DA_UNKNOWN												= 0,					/**< Unknown or none. */

		MX_DA_X86_16												= 0x0100,				/**< 8086 through 80286 and 16-bit modes of later x86 CPUs (real, virtual-8086, 16-bit protected). */
		MX_DA_X86_32,																		/**< IA-32 (32-bit protected mode and compatibility mode). */
		MX_DA_X86_64,																		/**< x86-64 (64-bit long mode). */
		MX_DA_V30,																			/**< NEC V20/V30/V30MZ (WonderSwan): 8086 with NEC extensions (and 8080 emulation mode). */

		MX_DA_8080													= 0x0200,				/**< Intel 8080. */
		MX_DA_8085,																			/**< Intel 8085. */
		MX_DA_Z80,																			/**< Zilog Z80 (Master System, Game Gear, MSX, ColecoVision, ZX Spectrum, Genesis sound CPU, Neo Geo sound CPU). */
		MX_DA_Z180,																			/**< Zilog Z180/Hitachi HD64180. */
		MX_DA_EZ80,																			/**< Zilog eZ80 (24-bit ADL mode). */
		MX_DA_R800,																			/**< ASCII R800 (MSX turbo R). */
		MX_DA_SM83,																			/**< Sharp SM83/LR35902 (Game Boy, Game Boy Color). */

		MX_DA_6502													= 0x0300,				/**< MOS 6502/6507/6510/8502 (NMOS, including the undocumented opcodes): Atari 2600/8-bit, Commodore 64, Apple II. */
		MX_DA_2A03,																			/**< Ricoh 2A03/2A07 (NES/Famicom): NMOS 6502 without decimal mode. */
		MX_DA_65C02,																		/**< WDC 65C02/65SC02 (CMOS). */
		MX_DA_R65C02,																		/**< Rockwell R65C02 (adds RMB, SMB, BBR, BBS). */
		MX_DA_W65C02S,																		/**< WDC W65C02S (R65C02 plus WAI and STP). */
		MX_DA_65CE02,																		/**< CSG 65CE02. */
		MX_DA_HUC6280,																		/**< Hudson HuC6280 (PC Engine/TurboGrafx-16). */
		MX_DA_65816,																		/**< WDC 65C816/65802/Ricoh 5A22 (SNES) and the SA-1. */
		MX_DA_SPC700,																		/**< Sony SPC700 (SNES sound CPU). */

		MX_DA_6800													= 0x0400,				/**< Motorola 6800/6802. */
		MX_DA_6801,																			/**< Motorola 6801/6803/Hitachi 6301. */
		MX_DA_6805,																			/**< Motorola 6805/68HC05. */
		MX_DA_68HC08,																		/**< Motorola 68HC08/HCS08. */
		MX_DA_6809,																			/**< Motorola 6809 (Vectrex, Dragon, TRS-80 Color Computer). */
		MX_DA_HD6309,																		/**< Hitachi HD6309. */
		MX_DA_68HC11,																		/**< Motorola 68HC11. */
		MX_DA_68HC12,																		/**< Motorola 68HC12/HCS12. */

		MX_DA_68000													= 0x0500,				/**< Motorola 68000/68008/68EC000/68HC000/68070 (Genesis, Neo Geo, Amiga, Atari ST, Macintosh, CD-i, Saturn sound CPU). */
		MX_DA_68010,																		/**< Motorola 68010. */
		MX_DA_68020,																		/**< Motorola 68020/68EC020 (Amiga 1200). */
		MX_DA_68030,																		/**< Motorola 68030. */
		MX_DA_68040,																		/**< Motorola 68040. */
		MX_DA_68060,																		/**< Motorola 68060. */
		MX_DA_CPU32,																		/**< Motorola CPU32 (683xx). */
		MX_DA_COLDFIRE,																		/**< Freescale ColdFire. */

		MX_DA_8048													= 0x0600,				/**< Intel MCS-48 (Magnavox Odyssey 2). */
		MX_DA_8051,																			/**< Intel MCS-51. */
		MX_DA_F8,																			/**< Fairchild F8/Mostek 3870 (Channel F). */
		MX_DA_CDP1802,																		/**< RCA CDP1802 COSMAC (RCA Studio II). */
		MX_DA_CP1610,																		/**< General Instrument CP1610 (Intellivision). */
		MX_DA_TMS9900,																		/**< Texas Instruments TMS9900 (TI-99/4A). */
		MX_DA_2650,																			/**< Signetics 2650 (Arcadia 2001). */
		MX_DA_UPD7810,																		/**< NEC uPD7801/uPD7810 (Super Cassette Vision). */
		MX_DA_UPD7725,																		/**< NEC uPD7725/uPD77C25/uPD96050 (SNES DSP-1 through DSP-4, ST010, ST011). */
		MX_DA_TLCS900H,																		/**< Toshiba TLCS-900/H (Neo Geo Pocket). */
		MX_DA_S1C88,																		/**< Epson S1C88 (Pokemon mini). */
		MX_DA_SUPERFX,																		/**< Argonaut SuperFX/GSU (SNES cartridges). */
		MX_DA_SCU_DSP,																		/**< Sega Saturn SCU DSP. */
		MX_DA_JAGUAR_RISC,																	/**< Atari Jaguar GPU (Tom) and DSP (Jerry). */
		MX_DA_V810,																			/**< NEC V810 (Virtual Boy, PC-FX). */
		MX_DA_V850,																			/**< NEC/Renesas V850. */
		MX_DA_CHIP8,																		/**< CHIP-8, SUPER-CHIP, and XO-CHIP. */

		MX_DA_SH1													= 0x0700,				/**< Hitachi SH-1. */
		MX_DA_SH2,																			/**< Hitachi SH-2 (Saturn, 32X). */
		MX_DA_SH3,																			/**< Hitachi SH-3. */
		MX_DA_SH4,																			/**< Hitachi SH-4/SH-4A (Dreamcast). */
		MX_DA_H8_300,																		/**< Hitachi H8/300. */
		MX_DA_H8S,																			/**< Hitachi H8S and H8/300H. */

		MX_DA_MIPS_I												= 0x0800,				/**< MIPS I (R2000/R3000; PlayStation R3000A). */
		MX_DA_MIPS_II,																		/**< MIPS II. */
		MX_DA_MIPS_III,																		/**< MIPS III (R4000; Nintendo 64 VR4300). */
		MX_DA_MIPS_IV,																		/**< MIPS IV. */
		MX_DA_MIPS32,																		/**< MIPS32 (Release 1 through 6). */
		MX_DA_MIPS64,																		/**< MIPS64 (Release 1 through 6). */
		MX_DA_R5900,																		/**< Toshiba R5900 (PlayStation 2 Emotion Engine, with MMI and VU0 macro mode). */
		MX_DA_ALLEGREX,																		/**< Sony Allegrex (PlayStation Portable, with VFPU). */
		MX_DA_N64_RSP,																		/**< Nintendo 64 Reality Signal Processor. */
		MX_DA_PS2_VU,																		/**< PlayStation 2 Vector Units (micro mode). */
		MX_DA_MIPS16,																		/**< MIPS16e. */
		MX_DA_MICROMIPS,																	/**< microMIPS. */

		MX_DA_PPC32													= 0x0900,				/**< 32-bit PowerPC/Power ISA. */
		MX_DA_PPC64,																		/**< 64-bit PowerPC/Power ISA. */
		MX_DA_GEKKO,																		/**< IBM Gekko/Broadway (GameCube, Wii): PowerPC 750 with paired singles. */
		MX_DA_XENON,																		/**< IBM Xenon (Xbox 360): 64-bit PowerPC with VMX128. */
		MX_DA_CELL_SPU,																		/**< Cell Broadband Engine Synergistic Processor Unit (PlayStation 3). */
		MX_DA_PPC_VLE,																		/**< PowerPC Variable Length Encoding. */

		MX_DA_ARM_A26												= 0x0A00,				/**< ARMv1 through ARMv3 26-bit (Acorn Archimedes, 3DO ARM60 in 26-bit mode). */
		MX_DA_ARM_A32,																		/**< ARM A32 (ARMv4 through ARMv8 AArch32: GBA, DS, 3DS, and many others). */
		MX_DA_ARM_T16,																		/**< ARM Thumb (16-bit, ARMv4T through ARMv6). */
		MX_DA_ARM_T32,																		/**< ARM Thumb-2 (T32, ARMv6T2 and later, including M-profile). */
		MX_DA_ARM_A64,																		/**< ARM A64 (AArch64, ARMv8-A and later: Switch, phones, Apple silicon). */

		MX_DA_SPARC_V8												= 0x0B00,				/**< SPARC V7/V8 (32-bit). */
		MX_DA_SPARC_V9,																		/**< SPARC V9 (64-bit). */
		MX_DA_ALPHA,																		/**< DEC Alpha. */
		MX_DA_PA_RISC,																		/**< HP PA-RISC. */
		MX_DA_IA64,																			/**< Intel Itanium (IA-64). */
		MX_DA_M88K,																			/**< Motorola 88000. */
		MX_DA_RISCV32,																		/**< RISC-V RV32. */
		MX_DA_RISCV64,																		/**< RISC-V RV64. */
		MX_DA_RISCV128,																		/**< RISC-V RV128. */
		MX_DA_LOONGARCH32,																	/**< LoongArch32. */
		MX_DA_LOONGARCH64,																	/**< LoongArch64. */
		MX_DA_OPENRISC,																		/**< OpenRISC 1000. */
		MX_DA_XTENSA,																		/**< Tensilica Xtensa. */
		MX_DA_HEXAGON,																		/**< Qualcomm Hexagon. */
		MX_DA_NIOS2,																		/**< Altera Nios II. */
		MX_DA_MICROBLAZE,																	/**< Xilinx MicroBlaze. */
		MX_DA_Z8000,																		/**< Zilog Z8000. */
		MX_DA_NS32000,																		/**< National Semiconductor NS32000. */
		MX_DA_PDP8,																			/**< DEC PDP-8. */
		MX_DA_PDP11,																		/**< DEC PDP-11. */
		MX_DA_VAX,																			/**< DEC VAX. */
		MX_DA_S390,																			/**< IBM System/360 through z/Architecture. */

		MX_DA_AVR													= 0x0C00,				/**< Atmel/Microchip AVR. */
		MX_DA_PIC12,																		/**< Microchip PIC baseline (12-bit instruction words). */
		MX_DA_PIC14,																		/**< Microchip PIC mid-range (14-bit instruction words). */
		MX_DA_PIC16,																		/**< Microchip PIC18 (16-bit instruction words). */
		MX_DA_PIC24,																		/**< Microchip PIC24/dsPIC (24-bit instruction words). */
		MX_DA_MSP430,																		/**< Texas Instruments MSP430. */
		MX_DA_MSP430X,																		/**< Texas Instruments MSP430X. */
		MX_DA_STM8,																			/**< STMicroelectronics STM8. */
		MX_DA_RX,																			/**< Renesas RX. */
		MX_DA_BLACKFIN,																		/**< Analog Devices Blackfin. */
		MX_DA_TMS320C6X,																	/**< Texas Instruments TMS320C6000. */
		MX_DA_DSP56K,																		/**< Motorola DSP56000/DSP56001 (Atari Falcon, NeXT). */

		MX_DA_JVM													= 0x0D00,				/**< Java virtual machine bytecode. */
		MX_DA_CIL,																			/**< .NET Common Intermediate Language. */
		MX_DA_DALVIK,																		/**< Android Dalvik bytecode. */
		MX_DA_WASM,																			/**< WebAssembly. */
		MX_DA_EBPF,																			/**< Extended Berkeley Packet Filter. */
		MX_DA_SPIRV,																		/**< SPIR-V. */
		MX_DA_DXBC,																			/**< Direct3D shader bytecode (DXBC). */
		MX_DA_NV_SASS,																		/**< NVIDIA GPU machine code (SASS). */
		MX_DA_AMD_GCN,																		/**< AMD GPU machine code (GCN, CDNA, RDNA). */
		MX_DA_PICA200,																		/**< DMP PICA200 shader units (Nintendo 3DS vertex and geometry shaders). */
	};

	/** Families of instruction sets (for grouping). */
	enum MX_DIS_FAMILY : uint16_t {
		MX_DF_UNKNOWN,																		/**< Unknown. */
		MX_DF_X86,																			/**< x86. */
		MX_DF_8080,																			/**< 8080, Z80, and descendants. */
		MX_DF_6502,																			/**< 6502 and descendants. */
		MX_DF_6800,																			/**< 6800, 6809, and descendants. */
		MX_DF_68K,																			/**< 68000 and descendants. */
		MX_DF_MICROCONTROLLER,																/**< 8-bit and 16-bit microcontrollers and early microprocessors. */
		MX_DF_SUPERH,																		/**< SuperH and H8. */
		MX_DF_MIPS,																			/**< MIPS. */
		MX_DF_POWERPC,																		/**< POWER and PowerPC. */
		MX_DF_ARM,																			/**< ARM. */
		MX_DF_RISC,																			/**< Other RISC instruction sets. */
		MX_DF_CISC,																			/**< Other CISC instruction sets. */
		MX_DF_DSP,																			/**< Digital signal processors and coprocessors. */
		MX_DF_VIRTUAL,																		/**< Virtual machines and bytecode. */
		MX_DF_GPU,																			/**< Graphics processors. */
	};

	/** Byte orders. */
	enum MX_DIS_ENDIAN : uint8_t {
		MX_DE_NONE,																			/**< No multi-byte values. */
		MX_DE_LITTLE,																		/**< Little-endian. */
		MX_DE_BIG,																			/**< Big-endian. */
		MX_DE_BI_LITTLE,																	/**< Selectable, little-endian by default. */
		MX_DE_BI_BIG,																		/**< Selectable, big-endian by default. */
		MX_DE_MIDDLE,																		/**< 16-bit words little-endian, stored high word first (PDP-11 32-bit values). */
	};

	/** Properties of an instruction set (MX_DIS_ISA_INFO::ui32Flags). */
	enum MX_DIS_ISA_FLAGS : uint32_t {
		MX_DIF_VARIABLE_LENGTH										= (1U << 0),			/**< Instructions differ in length. */
		MX_DIF_MODE_LENGTH											= (1U << 1),			/**< The length of an instruction depends on the CPU mode (65816 M/X flags, x86 operand size). */
		MX_DIF_DELAY_SLOTS											= (1U << 2),			/**< Branches (or loads) have delay slots. */
		MX_DIF_ANNULLED_SLOTS										= (1U << 3),			/**< Delay slots can be annulled (branch-likely, nullification). */
		MX_DIF_PREDICATED											= (1U << 4),			/**< Instructions can be predicated (conditionally executed). */
		MX_DIF_STATUS_FLAGS											= (1U << 5),			/**< Has a status (flags) register set by arithmetic. */
		MX_DIF_CARRY_IS_BORROW										= (1U << 6),			/**< After a subtraction or comparison, carry set means a borrow occurred (x86, 68000, Z80); otherwise carry set means no borrow (6502, ARM, PowerPC). */
		MX_DIF_PACKETS												= (1U << 7),			/**< Instructions are grouped into packets, bundles, or VLIW words. */
		MX_DIF_SEGMENTED											= (1U << 8),			/**< Addresses are formed from segments or banks. */
		MX_DIF_HARVARD												= (1U << 9),			/**< Code and data are in separate address spaces. */
		MX_DIF_WORD_ADDRESSED										= (1U << 10),			/**< Code addresses count instruction units rather than bytes. */
		MX_DIF_INTERWORKING											= (1U << 11),			/**< Branches can switch to another instruction set (ARM/Thumb, MIPS/MIPS16). */
		MX_DIF_STACK_MACHINE										= (1U << 12),			/**< Operands are taken from an operand stack. */
		MX_DIF_VIRTUAL												= (1U << 13),			/**< A virtual machine or intermediate representation. */
		MX_DIF_UNDOCUMENTED											= (1U << 14),			/**< Has widely used undocumented opcodes. */
		MX_DIF_LOAD_STORE											= (1U << 15),			/**< Only loads and stores access memory. */
		MX_DIF_ACCUMULATOR											= (1U << 16),			/**< Accumulator-based. */
		MX_DIF_DIRECT_PAGE											= (1U << 17),			/**< Has zero-page/direct-page addressing. */
		MX_DIF_PC_IS_REGISTER										= (1U << 18),			/**< The program counter is a general register (ARM A32, PDP-11, VAX). */
		MX_DIF_REGISTER_WINDOWS										= (1U << 19),			/**< Has register windows (SPARC, Xtensa). */
		MX_DIF_ZERO_REGISTER										= (1U << 20),			/**< Has a register hard-wired to zero. */
		MX_DIF_PRIVILEGE_LEVELS										= (1U << 21),			/**< Has privileged (supervisor) instructions. */
		MX_DIF_FPU													= (1U << 22),			/**< Has (or commonly has) floating-point instructions. */
		MX_DIF_SIMD													= (1U << 23),			/**< Has (or commonly has) vector instructions. */
		MX_DIF_DECIMAL_MODE											= (1U << 24),			/**< Has a decimal (BCD) arithmetic mode flag. */
		MX_DIF_SHADOW_REGISTERS										= (1U << 25),			/**< Has alternate register sets (Z80). */
		MX_DIF_UNITS_NOT_BYTES										= (1U << 26),			/**< Instruction units are not 8 bits (12-bit, 14-bit, 24-bit, ... words). */
	};

	/** Modes of the CPU that affect decoding (MX_DIS_CONTEXT::ui32Mode). */
	enum MX_DIS_MODE : uint32_t {
		MX_DM_OPERAND_16											= (1U << 0),			/**< The default operand size is 16 bits (x86 16-bit code segment). */
		MX_DM_OPERAND_32											= (1U << 1),			/**< The default operand size is 32 bits. */
		MX_DM_OPERAND_64											= (1U << 2),			/**< The default operand size is 64 bits. */
		MX_DM_ADDRESS_16											= (1U << 3),			/**< The default address size is 16 bits. */
		MX_DM_ADDRESS_32											= (1U << 4),			/**< The default address size is 32 bits. */
		MX_DM_ADDRESS_64											= (1U << 5),			/**< The default address size is 64 bits. */
		MX_DM_REAL													= (1U << 6),			/**< x86 real mode. */
		MX_DM_VIRTUAL_8086											= (1U << 7),			/**< x86 virtual-8086 mode. */
		MX_DM_PROTECTED												= (1U << 8),			/**< x86 protected mode. */
		MX_DM_LONG													= (1U << 9),			/**< x86 long mode. */
		MX_DM_THUMB													= (1U << 10),			/**< ARM Thumb state (or another alternate instruction set: MIPS16, microMIPS). */
		MX_DM_EMULATION												= (1U << 11),			/**< 65816 emulation mode (E = 1), or V30 8080-emulation mode. */
		MX_DM_ACCUMULATOR_8											= (1U << 12),			/**< 65816 M = 1 (8-bit accumulator and memory). */
		MX_DM_INDEX_8												= (1U << 13),			/**< 65816 X = 1 (8-bit index registers). */
		MX_DM_DECIMAL												= (1U << 14),			/**< Decimal mode is on (6502 D flag). */
		MX_DM_SUPERVISOR											= (1U << 15),			/**< Supervisor/kernel privilege. */
		MX_DM_HYPERVISOR											= (1U << 16),			/**< Hypervisor privilege. */
		MX_DM_BIG_ENDIAN											= (1U << 17),			/**< Big-endian (for bi-endian instruction sets). */
		MX_DM_COMPRESSED											= (1U << 18),			/**< Compressed instructions are enabled (RISC-V C). */
		MX_DM_DELAY_SLOT											= (1U << 19),			/**< The instruction is in a delay slot. */
		MX_DM_IT_BLOCK												= (1U << 20),			/**< The instruction is in an ARM IT block (see MX_DIS_CONTEXT::ui32ItState). */
		MX_DM_ADL													= (1U << 21),			/**< eZ80 ADL (24-bit) mode. */
		MX_DM_PAGED													= (1U << 22),			/**< Paging/MMU translation is on. */
		MX_DM_SCHIP													= (1U << 23),			/**< CHIP-8: SUPER-CHIP instructions. */
		MX_DM_XOCHIP												= (1U << 24),			/**< CHIP-8: XO-CHIP instructions. */
	};

	/** How much Decode() works out (MX_DIS_DECODE_OPTIONS::ui8Level).  Text is made separately by a formatter. */
	enum MX_DIS_DECODE_LEVEL : uint8_t {
		MX_DDL_LENGTH,																		/**< The length only (OllyDbg DISASM_SIZE). */
		MX_DDL_INFO,																		/**< Length, mnemonic, operands, flow, prefixes, errors, and warnings (OllyDbg DISASM_DATA). */
		MX_DDL_FULL,																		/**< Everything, including registers and flags read and written, effects, and timing (OllyDbg DISASM_CODE). */
	};

	/** Features that are accepted (MX_DIS_DECODE_OPTIONS::ui32Accept, MX_DIS_ASM_OPTIONS::ui32Accept).  An instruction using a feature that is not accepted gets MX_DER_NOT_ACCEPTED. */
	enum MX_DIS_ACCEPT : uint32_t {
		MX_DAC_FAR														= (1U << 0),		/**< Far calls, jumps, returns, and addresses (OllyDbg farcalls). */
		MX_DAC_VXD														= (1U << 1),		/**< VxD calls (Windows 95/98, OllyDbg decodevxd). */
		MX_DAC_PRIVILEGED												= (1U << 2),		/**< Privileged instructions (OllyDbg privileged). */
		MX_DAC_IO														= (1U << 3),		/**< I/O instructions (OllyDbg iocommand). */
		MX_DAC_BAD_SHIFT												= (1U << 4),		/**< Shift counts out of range (OllyDbg badshift). */
		MX_DAC_EXTRA_PREFIXES											= (1U << 5),		/**< Superfluous prefixes (OllyDbg extraprefix). */
		MX_DAC_LOCK														= (1U << 6),		/**< LOCK prefixes (OllyDbg lockedbus). */
		MX_DAC_UNALIGNED_STACK											= (1U << 7),		/**< Unaligned stack operations (OllyDbg stackalign). */
		MX_DAC_UNDOCUMENTED												= (1U << 8),		/**< Undocumented (but stable) opcodes. */
		MX_DAC_UNSTABLE													= (1U << 9),		/**< Undocumented opcodes with unstable results (6502 XAA, LAX #). */
		MX_DAC_RESERVED													= (1U << 10),		/**< Reserved encodings (decoded as their most likely meaning). */
		MX_DAC_UNPREDICTABLE											= (1U << 11),		/**< Encodings whose behavior is unpredictable. */
		MX_DAC_DEPRECATED												= (1U << 12),		/**< Deprecated or obsolete instructions. */
		MX_DAC_NONSTANDARD												= (1U << 13),		/**< Non-standard (alternate) encodings of instructions. */
		MX_DAC_ALL														= 0xFFFFFFFFU,		/**< Everything. */
	};

	/** Operating systems assumed when judging whether an instruction is dangerous (MX_DIS_DECODE_OPTIONS::ui8TargetOs). */
	enum MX_DIS_TARGET_OS : uint8_t {
		MX_DTO_NONE,																		/**< No operating system (bare metal, consoles). */
		MX_DTO_WINDOWS_NT,																	/**< Windows NT and later (OllyDbg iswindowsnt). */
		MX_DTO_WINDOWS_9X,																	/**< Windows 95/98/Me. */
		MX_DTO_UNIX,																		/**< Unix-like. */
	};

	/** Errors found while decoding (MX_DIS_INSTRUCTION::ui32Errors).  A superset of OllyDbg's DAE_xxx. */
	enum MX_DIS_ERRORS : uint32_t {
		MX_DER_NONE														= 0,				/**< No error. */
		MX_DER_BAD_OPCODE												= (1U << 0),		/**< Unrecognized instruction (DAE_BADCMD). */
		MX_DER_TRUNCATED												= (1U << 1),		/**< The instruction crosses the end of the bytes given (DAE_CROSS). */
		MX_DER_BAD_SEGMENT												= (1U << 2),		/**< Undefined segment register (DAE_BADSEG). */
		MX_DER_MEMORY_REQUIRED											= (1U << 3),		/**< A register where only memory is allowed (DAE_MEMORY). */
		MX_DER_REGISTER_REQUIRED										= (1U << 4),		/**< Memory where only a register is allowed (DAE_REGISTER). */
		MX_DER_INTERNAL													= (1U << 5),		/**< Internal error (DAE_INTERN). */
		MX_DER_BAD_LOCK													= (1U << 6),		/**< LOCK on an instruction that cannot be locked. */
		MX_DER_BAD_PREFIX												= (1U << 7),		/**< Invalid prefix or combination of prefixes. */
		MX_DER_TOO_LONG													= (1U << 8),		/**< Longer than the instruction set allows (x86: 15 bytes). */
		MX_DER_BAD_REGISTER												= (1U << 9),		/**< Nonexistent register (x86 CR9, DR8). */
		MX_DER_RESERVED													= (1U << 10),		/**< Reserved encoding. */
		MX_DER_UNDEFINED												= (1U << 11),		/**< Architecturally undefined (raises an undefined-instruction exception). */
		MX_DER_UNPREDICTABLE											= (1U << 12),		/**< Architecturally unpredictable (ARM UNPREDICTABLE). */
		MX_DER_MISALIGNED												= (1U << 13),		/**< The address of the instruction is not aligned. */
		MX_DER_MODE														= (1U << 14),		/**< Not valid in the current mode (such as 64-bit-only or invalid in 64-bit mode). */
		MX_DER_MODEL													= (1U << 15),		/**< Not supported by the selected CPU model or enabled extensions. */
		MX_DER_BAD_OPERAND												= (1U << 16),		/**< Invalid operand or combination of operands. */
		MX_DER_BAD_CONDITION											= (1U << 17),		/**< Invalid condition code. */
		MX_DER_NOT_ACCEPTED												= (1U << 18),		/**< Uses a feature not accepted by MX_DIS_DECODE_OPTIONS::ui32Accept. */
		MX_DER_NO_MEMORY												= (1U << 19),		/**< The bytes of the instruction could not be read. */
		MX_DER_BAD_PACKET												= (1U << 20),		/**< Invalid packet, bundle, or template (VLIW). */
	};

	/** Warnings found while decoding (MX_DIS_INSTRUCTION::ui64Warnings).  A superset of OllyDbg's DAW_xxx. */
	enum MX_DIS_WARNINGS : uint64_t {
		MX_DW_FAR														= (1ULL << 0),		/**< Far jump, call, or return (DAW_FARADDR). */
		MX_DW_SEGMENT_LOAD												= (1ULL << 1),		/**< Loads a segment register (DAW_SEGMENT). */
		MX_DW_PRIVILEGED												= (1ULL << 2),		/**< Privileged instruction (DAW_PRIV). */
		MX_DW_IO														= (1ULL << 3),		/**< I/O instruction (DAW_IO). */
		MX_DW_SHIFT_RANGE												= (1ULL << 4),		/**< Shift count out of range (DAW_SHIFT). */
		MX_DW_SUPERFLUOUS_PREFIX										= (1ULL << 5),		/**< Superfluous prefix (DAW_PREFIX). */
		MX_DW_LOCK														= (1ULL << 6),		/**< Has a LOCK prefix (DAW_LOCK). */
		MX_DW_UNALIGNED_STACK											= (1ULL << 7),		/**< Unaligned stack operation (DAW_STACK). */
		MX_DW_DANGEROUS_9X												= (1ULL << 8),		/**< May corrupt Windows 95/98 if executed (DAW_DANGER95). */
		MX_DW_DANGEROUS													= (1ULL << 9),		/**< May corrupt any operating system if executed (DAW_DANGEROUS). */
		MX_DW_DATA_SIZE_PREFIX											= (1ULL << 10),		/**< Superfluous operand-size prefix. */
		MX_DW_ADDRESS_SIZE_PREFIX										= (1ULL << 11),		/**< Superfluous address-size prefix. */
		MX_DW_SEGMENT_PREFIX											= (1ULL << 12),		/**< Superfluous segment prefix. */
		MX_DW_REP_PREFIX												= (1ULL << 13),		/**< Superfluous or meaningless REP prefix. */
		MX_DW_DEFAULT_SEGMENT											= (1ULL << 14),		/**< Explicit default segment. */
		MX_DW_IP_TRUNCATED												= (1ULL << 15),		/**< A 16-bit jump that truncates the instruction pointer. */
		MX_DW_SEGMENT_MODIFIED											= (1ULL << 16),		/**< Modifies a segment register. */
		MX_DW_STACK_POINTER												= (1ULL << 17),		/**< Unusual use of the stack pointer. */
		MX_DW_NONSTANDARD_ENCODING										= (1ULL << 18),		/**< A non-standard (alternate) encoding of an instruction. */
		MX_DW_UNDOCUMENTED												= (1ULL << 19),		/**< Undocumented opcode. */
		MX_DW_UNSTABLE													= (1ULL << 20),		/**< Undocumented opcode with unstable results. */
		MX_DW_DEPRECATED												= (1ULL << 21),		/**< Deprecated or obsolete. */
		MX_DW_RARE														= (1ULL << 22),		/**< Rarely used by programs (OllyDbg C_RARE). */
		MX_DW_UNPREDICTABLE												= (1ULL << 23),		/**< Unpredictable behavior. */
		MX_DW_RESERVED_BITS												= (1ULL << 24),		/**< Reserved or ignored bits are set. */
		MX_DW_PAGE_WRAP													= (1ULL << 25),		/**< An address wraps within a page or bank (6502 JMP ($xxFF), zero-page indexing). */
		MX_DW_PAGE_CROSS												= (1ULL << 26),		/**< Crossing a page costs extra time. */
		MX_DW_BRANCH_IN_DELAY_SLOT										= (1ULL << 27),		/**< A branch in a delay slot. */
		MX_DW_UNALIGNED_TARGET											= (1ULL << 28),		/**< The destination of a branch is not aligned. */
		MX_DW_TARGET_OUTSIDE											= (1ULL << 29),		/**< The destination of a branch is outside of known memory. */
		MX_DW_SELF_BRANCH												= (1ULL << 30),		/**< Branches to itself (an endless loop unless interrupted). */
		MX_DW_WRITES_PC													= (1ULL << 31),		/**< Writes the program counter as data (ARM MOV PC, ...). */
		MX_DW_MODE_SWITCH												= (1ULL << 32),		/**< Changes the CPU mode, so following instructions decode differently. */
		MX_DW_FILLER													= (1ULL << 33),		/**< Padding (a NOP-like instruction used for alignment). */
		MX_DW_NO_EFFECT													= (1ULL << 34),		/**< Has no effect (MOV EAX, EAX). */
		MX_DW_AMBIGUOUS_SIZE											= (1ULL << 35),		/**< The operand size cannot be told from the operands. */
		MX_DW_INTERRUPTS												= (1ULL << 36),		/**< Changes whether interrupts are enabled. */
		MX_DW_HALTS														= (1ULL << 37),		/**< Stops the CPU. */
		MX_DW_SELF_MODIFYING											= (1ULL << 38),		/**< Writes to its own code. */
		MX_DW_UNKNOWN_TARGET											= (1ULL << 39),		/**< The destination of a branch cannot be determined. */
		MX_DW_CPU_BUG													= (1ULL << 40),		/**< Triggers a known CPU erratum. */
	};

	/** Kinds of control flow (MX_DIS_INSTRUCTION::ui8Flow). */
	enum MX_DIS_FLOW : uint8_t {
		MX_DFL_NONE,																		/**< Continues to the next instruction. */
		MX_DFL_JUMP,																		/**< Unconditional jump. */
		MX_DFL_JUMP_COND,																	/**< Conditional jump. */
		MX_DFL_CALL,																		/**< Unconditional call. */
		MX_DFL_CALL_COND,																	/**< Conditional call (Z80 CALL cc). */
		MX_DFL_RETURN,																		/**< Unconditional return. */
		MX_DFL_RETURN_COND,																	/**< Conditional return (Z80 RET cc). */
		MX_DFL_RETURN_INTERRUPT,															/**< Return from an interrupt or exception. */
		MX_DFL_INTERRUPT,																	/**< Software interrupt, trap, system call, or break. */
		MX_DFL_INTERRUPT_COND,																/**< Conditional trap (x86 INTO, 68000 TRAPV/TRAPcc). */
		MX_DFL_LOOP,																		/**< Decrement and branch (x86 LOOP, Z80 DJNZ, 68000 DBcc). */
		MX_DFL_SKIP,																		/**< Conditionally skips the next instruction (PIC BTFSC, AVR SBRS). */
		MX_DFL_REPEAT,																		/**< Repeats itself (x86 REP string, Z80 LDIR, 65816 MVN). */
		MX_DFL_HALT,																		/**< Stops the CPU (x86 HLT, 65C02 STP). */
		MX_DFL_WAIT,																		/**< Waits for an interrupt (65C02 WAI, ARM WFI, Z80 HALT). */
		MX_DFL_EXCEPTION,																	/**< Always raises an exception (x86 UD2, 6502 JAM). */
		MX_DFL_TASK_SWITCH,																	/**< Task switch (x86 far jump through a task gate). */
	};

	/** Details of control flow (MX_DIS_INSTRUCTION::ui32FlowFlags). */
	enum MX_DIS_FLOW_FLAGS : uint32_t {
		MX_DFF_RELATIVE													= (1U << 0),		/**< The destination is relative to the program counter. */
		MX_DFF_ABSOLUTE													= (1U << 1),		/**< The destination is an absolute address. */
		MX_DFF_INDIRECT													= (1U << 2),		/**< The destination is taken from a register or memory. */
		MX_DFF_TABLE													= (1U << 3),		/**< The destination is taken from a table (switch); see MX_DIS_INSTRUCTION::ui64TableAddress. */
		MX_DFF_FAR														= (1U << 4),		/**< Changes the segment, bank, or address space. */
		MX_DFF_SHORT													= (1U << 5),		/**< Short (8-bit) displacement. */
		MX_DFF_LINK														= (1U << 6),		/**< Saves the return address in a register (BL, JAL). */
		MX_DFF_DELAYED													= (1U << 7),		/**< Has a delay slot (see MX_DIS_INSTRUCTION::ui8DelaySlots). */
		MX_DFF_ANNULLED													= (1U << 8),		/**< The delay slot is executed only if the branch is taken (likely/annulled). */
		MX_DFF_FALLS_THROUGH											= (1U << 9),		/**< Execution may continue at the next instruction. */
		MX_DFF_NO_RETURN												= (1U << 10),		/**< A call known not to return. */
		MX_DFF_HINT_TAKEN												= (1U << 11),		/**< Hinted as taken. */
		MX_DFF_HINT_NOT_TAKEN											= (1U << 12),		/**< Hinted as not taken. */
		MX_DFF_INTERWORKING												= (1U << 13),		/**< May switch the instruction set (ARM BX/BLX). */
		MX_DFF_PRIVILEGE_CHANGE											= (1U << 14),		/**< Changes privilege (SYSCALL, IRET). */
		MX_DFF_TARGET_KNOWN												= (1U << 15),		/**< MX_DIS_INSTRUCTION::ui64Targets holds the destinations. */
	};

	/** Conditions (MX_DIS_INSTRUCTION::ui8Condition).  Each describes what is tested; how it maps onto flags is decided per instruction set. */
	enum MX_DIS_CONDITION : uint8_t {
		MX_DC_ALWAYS,																		/**< Always (unconditional). */
		MX_DC_NEVER,																		/**< Never. */
		MX_DC_EQ,																			/**< Equal/zero (Z = 1). */
		MX_DC_NE,																			/**< Not equal/not zero (Z = 0). */
		MX_DC_CS,																			/**< Carry set. */
		MX_DC_CC,																			/**< Carry clear. */
		MX_DC_MI,																			/**< Negative/minus (N = 1). */
		MX_DC_PL,																			/**< Positive/plus (N = 0). */
		MX_DC_VS,																			/**< Overflow set. */
		MX_DC_VC,																			/**< Overflow clear. */
		MX_DC_HI,																			/**< Unsigned higher. */
		MX_DC_LS,																			/**< Unsigned lower or same. */
		MX_DC_HS,																			/**< Unsigned higher or same. */
		MX_DC_LO,																			/**< Unsigned lower. */
		MX_DC_GE,																			/**< Signed greater than or equal. */
		MX_DC_LT,																			/**< Signed less than. */
		MX_DC_GT,																			/**< Signed greater than. */
		MX_DC_LE,																			/**< Signed less than or equal. */
		MX_DC_PE,																			/**< Parity even. */
		MX_DC_PO,																			/**< Parity odd. */
		MX_DC_HC_SET,																		/**< Half-carry set. */
		MX_DC_HC_CLEAR,																		/**< Half-carry clear. */
		MX_DC_COUNT_ZERO,																	/**< A counter register is zero (x86 JCXZ). */
		MX_DC_COUNT_NOT_ZERO,																/**< A counter, after decrementing, is not zero (LOOP, DJNZ, DBRA). */
		MX_DC_COUNT_NOT_ZERO_EQ,															/**< As MX_DC_COUNT_NOT_ZERO and Z = 1 (LOOPE). */
		MX_DC_COUNT_NOT_ZERO_NE,															/**< As MX_DC_COUNT_NOT_ZERO and Z = 0 (LOOPNE). */
		MX_DC_BIT_SET,																		/**< A tested bit is set (BBS, BRSET, BTFSS, SBRS). */
		MX_DC_BIT_CLEAR,																	/**< A tested bit is clear (BBR, BRCLR, BTFSC, SBRC). */
		MX_DC_REG_EQ,																		/**< Two registers are equal (MIPS BEQ, RISC-V BEQ). */
		MX_DC_REG_NE,																		/**< Two registers differ. */
		MX_DC_REG_LT,																		/**< A register is less than another (signed). */
		MX_DC_REG_GE,																		/**< A register is greater than or equal to another (signed). */
		MX_DC_REG_LTU,																		/**< A register is less than another (unsigned). */
		MX_DC_REG_GEU,																		/**< A register is greater than or equal to another (unsigned). */
		MX_DC_REG_LTZ,																		/**< A register is less than zero. */
		MX_DC_REG_GEZ,																		/**< A register is greater than or equal to zero. */
		MX_DC_REG_LEZ,																		/**< A register is less than or equal to zero. */
		MX_DC_REG_GTZ,																		/**< A register is greater than zero. */
		MX_DC_REG_ZERO,																		/**< A register is zero (ARM CBZ). */
		MX_DC_REG_NOT_ZERO,																	/**< A register is not zero (ARM CBNZ). */
		MX_DC_PREDICATE_TRUE,																/**< A predicate register is true. */
		MX_DC_PREDICATE_FALSE,																/**< A predicate register is false. */
		MX_DC_FP_UNORDERED,																	/**< Floating-point comparison was unordered. */
		MX_DC_FP_ORDERED,																	/**< Floating-point comparison was ordered. */
		MX_DC_FP_TRUE,																		/**< A floating-point condition flag is true (MIPS BC1T). */
		MX_DC_FP_FALSE,																		/**< A floating-point condition flag is false (MIPS BC1F). */
		MX_DC_COPROCESSOR,																	/**< A coprocessor condition (see MX_DIS_INSTRUCTION::ui8RawCondition). */
		MX_DC_OTHER,																		/**< Specific to the instruction set (see MX_DIS_INSTRUCTION::ui8RawCondition). */
	};

	/** Results of CDisassemblerBase::EvaluateCondition() (OllyDbg Checkcondition()). */
	enum MX_DIS_CONDITION_RESULT : uint8_t {
		MX_DCR_FALSE,																		/**< The condition is false. */
		MX_DCR_TRUE,																		/**< The condition is true. */
		MX_DCR_UNKNOWN,																		/**< The condition cannot be evaluated from what is known. */
	};

	/** Status flags (MX_DIS_INSTRUCTION::ui64FlagsRead and friends, MX_DIS_CPU_STATE::ui64Flags).  Bits 48 and above are specific to each instruction set. */
	enum MX_DIS_STATUS_FLAGS : uint64_t {
		MX_DSF_CARRY													= (1ULL << 0),		/**< Carry (x86 CF, 6502 C, 68000 C, Z80 C, ARM C, PowerPC XER[CA]). */
		MX_DSF_ZERO														= (1ULL << 1),		/**< Zero. */
		MX_DSF_NEGATIVE													= (1ULL << 2),		/**< Negative/sign. */
		MX_DSF_OVERFLOW													= (1ULL << 3),		/**< Signed overflow. */
		MX_DSF_HALF_CARRY												= (1ULL << 4),		/**< Half carry/auxiliary carry. */
		MX_DSF_PARITY													= (1ULL << 5),		/**< Parity (Z80 P/V when used as parity). */
		MX_DSF_DIRECTION												= (1ULL << 6),		/**< String direction. */
		MX_DSF_INTERRUPT												= (1ULL << 7),		/**< Interrupt enable or mask (x86 IF, 6502 I, 68000 IPL). */
		MX_DSF_TRAP														= (1ULL << 8),		/**< Single-step trap/trace. */
		MX_DSF_DECIMAL													= (1ULL << 9),		/**< Decimal mode (6502 D). */
		MX_DSF_BREAK													= (1ULL << 10),		/**< Break (6502 B). */
		MX_DSF_EXTEND													= (1ULL << 11),		/**< Extend (68000 X). */
		MX_DSF_SUBTRACT													= (1ULL << 12),		/**< Last operation was a subtraction (Z80/SM83 N). */
		MX_DSF_INDEX_8													= (1ULL << 13),		/**< 65816 X. */
		MX_DSF_MEMORY_8													= (1ULL << 14),		/**< 65816 M. */
		MX_DSF_EMULATION												= (1ULL << 15),		/**< 65816 E. */
		MX_DSF_SATURATION												= (1ULL << 16),		/**< Sticky saturation (ARM Q). */
		MX_DSF_SUPERVISOR												= (1ULL << 17),		/**< Supervisor state (68000 S). */
		MX_DSF_THUMB													= (1ULL << 18),		/**< ARM T. */
		MX_DSF_FIQ_MASK													= (1ULL << 19),		/**< ARM F. */
		MX_DSF_ABORT_MASK												= (1ULL << 20),		/**< ARM A. */
		MX_DSF_ENDIAN													= (1ULL << 21),		/**< ARM E. */
		MX_DSF_GE														= (1ULL << 22),		/**< ARM GE[3:0] (SIMD). */
		MX_DSF_IOPL														= (1ULL << 23),		/**< x86 IOPL. */
		MX_DSF_NESTED_TASK												= (1ULL << 24),		/**< x86 NT. */
		MX_DSF_RESUME													= (1ULL << 25),		/**< x86 RF. */
		MX_DSF_VIRTUAL_8086												= (1ULL << 26),		/**< x86 VM. */
		MX_DSF_ALIGNMENT_CHECK											= (1ULL << 27),		/**< x86 AC. */
		MX_DSF_VIRTUAL_INTERRUPT										= (1ULL << 28),		/**< x86 VIF/VIP. */
		MX_DSF_ID														= (1ULL << 29),		/**< x86 ID. */
		MX_DSF_FPU_CONDITION											= (1ULL << 30),		/**< FPU condition codes (x87 C0-C3, FPSCR). */
		MX_DSF_FPU_EXCEPTION											= (1ULL << 31),		/**< FPU exception flags. */
		MX_DSF_VECTOR													= (1ULL << 32),		/**< Vector status (MXCSR, VSCR). */
		MX_DSF_MASTER													= (1ULL << 33),		/**< 68020 M. */
		MX_DSF_LESS														= (1ULL << 34),		/**< Less-than flag of compare-result registers (PowerPC CR LT). */
		MX_DSF_GREATER													= (1ULL << 35),		/**< Greater-than flag of compare-result registers (PowerPC CR GT). */
		MX_DSF_SUMMARY_OVERFLOW											= (1ULL << 36),		/**< PowerPC SO. */
		MX_DSF_TEST														= (1ULL << 37),		/**< Test/true bit (SuperH T, CHIP-8 VF used as a flag). */
		MX_DSF_FIRST_SPECIFIC											= (1ULL << 48),		/**< The first bit used for flags specific to an instruction set. */
	};

	/** Instruction groups (MX_DIS_INSTRUCTION::ui64Groups).  An instruction belongs to every group that applies. */
	enum MX_DIS_GROUPS : uint64_t {
		MX_DG_ARITHMETIC												= (1ULL << 0),		/**< Integer arithmetic. */
		MX_DG_LOGIC														= (1ULL << 1),		/**< Logical operations. */
		MX_DG_SHIFT														= (1ULL << 2),		/**< Shifts. */
		MX_DG_ROTATE													= (1ULL << 3),		/**< Rotates. */
		MX_DG_BIT														= (1ULL << 4),		/**< Bit manipulation and bit tests. */
		MX_DG_COMPARE													= (1ULL << 5),		/**< Comparisons and tests. */
		MX_DG_MOVE														= (1ULL << 6),		/**< Data movement between registers. */
		MX_DG_LOAD														= (1ULL << 7),		/**< Loads from memory. */
		MX_DG_STORE														= (1ULL << 8),		/**< Stores to memory. */
		MX_DG_EXCHANGE													= (1ULL << 9),		/**< Exchanges. */
		MX_DG_STACK														= (1ULL << 10),		/**< Pushes and pops (OllyDbg C_PSH, C_POP). */
		MX_DG_CONVERT													= (1ULL << 11),		/**< Conversions and extensions. */
		MX_DG_STRING													= (1ULL << 12),		/**< String operations. */
		MX_DG_BLOCK														= (1ULL << 13),		/**< Block transfers and searches (Z80 LDIR, 65816 MVN, HuC6280 TII). */
		MX_DG_IO														= (1ULL << 14),		/**< Port I/O. */
		MX_DG_FLAGS														= (1ULL << 15),		/**< Flag manipulation (OllyDbg C_FLG). */
		MX_DG_BRANCH													= (1ULL << 16),		/**< Control flow (OllyDbg C_JMP, C_JMC, C_CAL, C_RET). */
		MX_DG_INTERRUPT													= (1ULL << 17),		/**< Interrupts, traps, and system calls. */
		MX_DG_SYSTEM													= (1ULL << 18),		/**< System control. */
		MX_DG_PRIVILEGED												= (1ULL << 19),		/**< Privileged (OllyDbg C_PRI). */
		MX_DG_FPU														= (1ULL << 20),		/**< Floating point (OllyDbg C_FLT). */
		MX_DG_VECTOR													= (1ULL << 21),		/**< Vector/SIMD (OllyDbg C_MMX, C_NOW). */
		MX_DG_VECTOR_FLOAT												= (1ULL << 22),		/**< Vector floating point. */
		MX_DG_VECTOR_INTEGER											= (1ULL << 23),		/**< Vector integer. */
		MX_DG_MATRIX													= (1ULL << 24),		/**< Matrix/tile operations (AMX, SME). */
		MX_DG_CRYPTO													= (1ULL << 25),		/**< Cryptography and hashing. */
		MX_DG_ATOMIC													= (1ULL << 26),		/**< Atomic read-modify-write. */
		MX_DG_BARRIER													= (1ULL << 27),		/**< Memory barriers and fences. */
		MX_DG_CACHE														= (1ULL << 28),		/**< Cache and TLB maintenance. */
		MX_DG_PREFETCH													= (1ULL << 29),		/**< Prefetches. */
		MX_DG_NOP														= (1ULL << 30),		/**< No operation. */
		MX_DG_DECIMAL													= (1ULL << 31),		/**< BCD arithmetic. */
		MX_DG_MULTIPLY													= (1ULL << 32),		/**< Multiplication. */
		MX_DG_DIVIDE													= (1ULL << 33),		/**< Division. */
		MX_DG_MULTIPLY_ACCUMULATE										= (1ULL << 34),		/**< Multiply-accumulate. */
		MX_DG_SATURATING												= (1ULL << 35),		/**< Saturating arithmetic. */
		MX_DG_VIRTUALIZATION											= (1ULL << 36),		/**< Virtualization. */
		MX_DG_SECURITY													= (1ULL << 37),		/**< Security extensions (SGX, TrustZone, pointer authentication). */
		MX_DG_TRANSACTIONAL												= (1ULL << 38),		/**< Transactional memory. */
		MX_DG_DEBUG														= (1ULL << 39),		/**< Breakpoints and debugging. */
		MX_DG_CONDITIONAL												= (1ULL << 40),		/**< Conditional execution or selection (CMOVcc, SETcc, predicated). */
		MX_DG_LOOP														= (1ULL << 41),		/**< Loops. */
		MX_DG_REPEATABLE												= (1ULL << 42),		/**< Accepts a repeat prefix (OllyDbg C_REP). */
		MX_DG_LOCKABLE													= (1ULL << 43),		/**< Accepts a LOCK prefix. */
		MX_DG_UNDOCUMENTED												= (1ULL << 44),		/**< Undocumented ("illegal") opcode. */
		MX_DG_UNSTABLE													= (1ULL << 45),		/**< Undocumented opcode with unstable results. */
		MX_DG_RARE														= (1ULL << 46),		/**< Rarely used (OllyDbg C_RARE). */
		MX_DG_DANGEROUS													= (1ULL << 47),		/**< Dangerous to execute (OllyDbg C_DANGER). */
		MX_DG_DEPRECATED												= (1ULL << 48),		/**< Deprecated or obsolete. */
		MX_DG_PSEUDO													= (1ULL << 49),		/**< Pseudo-instruction or alias. */
		MX_DG_DATA														= (1ULL << 50),		/**< Data rather than an instruction (OllyDbg C_DAT). */
		MX_DG_PREFIX													= (1ULL << 51),		/**< A prefix decoded on its own. */
		MX_DG_COPROCESSOR												= (1ULL << 52),		/**< Coprocessor. */
		MX_DG_DSP														= (1ULL << 53),		/**< Signal processing. */
		MX_DG_ADDRESS													= (1ULL << 54),		/**< Address calculation (LEA, PEA, ADR). */
		MX_DG_FRAME														= (1ULL << 55),		/**< Stack frames (ENTER, LEAVE, LINK, UNLK). */
		MX_DG_SEGMENT													= (1ULL << 56),		/**< Segment and bank registers. */
		MX_DG_DESCRIPTOR												= (1ULL << 57),		/**< Descriptor tables. */
		MX_DG_IDENTIFY													= (1ULL << 58),		/**< CPU identification (CPUID). */
		MX_DG_TIMER														= (1ULL << 59),		/**< Time stamps and counters. */
		MX_DG_RANDOM													= (1ULL << 60),		/**< Random numbers. */
		MX_DG_POWER														= (1ULL << 61),		/**< Power management, halting, and waiting. */
		MX_DG_GRAPHICS													= (1ULL << 62),		/**< Graphics (CHIP-8 DRW, SuperFX PLOT). */
		MX_DG_SOUND														= (1ULL << 63),		/**< Sound. */
	};

	/** Effects on the CPU (MX_DIS_INSTRUCTION::ui32Effects). */
	enum MX_DIS_EFFECTS : uint32_t {
		MX_DEF_MODE_CHANGE												= (1U << 0),		/**< Changes how following instructions decode (65816 REP/SEP/XCE, x86 far jump). */
		MX_DEF_ISA_SWITCH												= (1U << 1),		/**< Switches the instruction set (ARM/Thumb). */
		MX_DEF_WIDTH_CHANGE												= (1U << 2),		/**< Changes register widths (65816 M/X). */
		MX_DEF_BANK_CHANGE												= (1U << 3),		/**< Changes a bank or segment register. */
		MX_DEF_DIRECT_PAGE_CHANGE										= (1U << 4),		/**< Changes the direct page (65816 TCD, 6809 DP). */
		MX_DEF_INTERRUPTS_ON											= (1U << 5),		/**< Enables interrupts. */
		MX_DEF_INTERRUPTS_OFF											= (1U << 6),		/**< Disables interrupts. */
		MX_DEF_INTERRUPT_SHADOW											= (1U << 7),		/**< Delays interrupts until after the next instruction (x86 STI, MOV SS). */
		MX_DEF_PRIVILEGE_CHANGE											= (1U << 8),		/**< Changes privilege. */
		MX_DEF_STACK_SWITCH												= (1U << 9),		/**< Switches stacks. */
		MX_DEF_SERIALIZING												= (1U << 10),		/**< Serializes execution. */
		MX_DEF_MEMORY_READ												= (1U << 11),		/**< Reads memory. */
		MX_DEF_MEMORY_WRITE												= (1U << 12),		/**< Writes memory. */
		MX_DEF_STACK_READ												= (1U << 13),		/**< Reads the stack. */
		MX_DEF_STACK_WRITE												= (1U << 14),		/**< Writes the stack. */
		MX_DEF_IO_READ													= (1U << 15),		/**< Reads an I/O port. */
		MX_DEF_IO_WRITE													= (1U << 16),		/**< Writes an I/O port. */
		MX_DEF_MAY_FAULT												= (1U << 17),		/**< May raise an exception. */
		MX_DEF_ALWAYS_FAULTS											= (1U << 18),		/**< Always raises an exception. */
		MX_DEF_DECIMAL_CHANGE											= (1U << 19),		/**< Changes decimal mode. */
		MX_DEF_ENDIAN_CHANGE											= (1U << 20),		/**< Changes the byte order (ARM SETEND). */
		MX_DEF_REGISTER_WINDOW											= (1U << 21),		/**< Moves the register window (SPARC SAVE/RESTORE). */
		MX_DEF_SHADOW_SWAP												= (1U << 22),		/**< Swaps register sets (Z80 EXX, EX AF, AF'). */
		MX_DEF_HALT														= (1U << 23),		/**< Stops the CPU. */
		MX_DEF_WAIT														= (1U << 24),		/**< Waits for an interrupt or event. */
		MX_DEF_CACHE													= (1U << 25),		/**< Affects caches or TLBs. */
		MX_DEF_ATOMIC													= (1U << 26),		/**< Atomic. */
		MX_DEF_TRANSACTION												= (1U << 27),		/**< Starts, ends, or aborts a transaction. */
		MX_DEF_CLEARS_REGISTERS											= (1U << 28),		/**< Clears registers (VZEROALL, x86 XOR r, r idiom). */
		MX_DEF_DEPENDENCY_BREAKING										= (1U << 29),		/**< Its result does not depend on its inputs (zero idioms). */
	};

	/** Kinds of prefixes (MX_DIS_PREFIX::ui8Kind).  MX_DIS_INSTRUCTION::ui64Prefixes has bit (1 << kind) set for each kind present. */
	enum MX_DIS_PREFIX_KIND : uint8_t {
		MX_DPK_NONE,																		/**< None. */
		MX_DPK_LOCK,																		/**< LOCK. */
		MX_DPK_REP,																			/**< REP/REPE/REPZ. */
		MX_DPK_REPNE,																		/**< REPNE/REPNZ. */
		MX_DPK_SEGMENT,																		/**< Segment override (MX_DIS_PREFIX::ui32Value holds the segment register ID). */
		MX_DPK_OPERAND_SIZE,																/**< Operand-size override. */
		MX_DPK_ADDRESS_SIZE,																/**< Address-size override. */
		MX_DPK_MANDATORY,																	/**< A prefix used as part of the opcode (x86 66/F2/F3 before SSE instructions). */
		MX_DPK_REX,																			/**< x86 REX. */
		MX_DPK_REX2,																		/**< x86 REX2 (APX). */
		MX_DPK_VEX2,																		/**< x86 2-byte VEX. */
		MX_DPK_VEX3,																		/**< x86 3-byte VEX. */
		MX_DPK_EVEX,																		/**< x86 EVEX. */
		MX_DPK_XOP,																			/**< AMD XOP. */
		MX_DPK_BND,																			/**< x86 BND (MPX). */
		MX_DPK_NOTRACK,																		/**< x86 NOTRACK (CET). */
		MX_DPK_XACQUIRE,																	/**< x86 XACQUIRE (HLE). */
		MX_DPK_XRELEASE,																	/**< x86 XRELEASE (HLE). */
		MX_DPK_BRANCH_TAKEN,																/**< Branch hint: taken. */
		MX_DPK_BRANCH_NOT_TAKEN,															/**< Branch hint: not taken. */
		MX_DPK_WAIT,																		/**< x86 WAIT/FWAIT before an FPU instruction. */
		MX_DPK_ESCAPE,																		/**< An opcode-map escape (x86 0F, 0F 38, 0F 3A; Z80 CB, ED). */
		MX_DPK_INDEX,																		/**< Selects an index register (Z80 DD/FD: IX/IY). */
		MX_DPK_PAGE,																		/**< Selects an opcode page (6809 10/11; 68HC11 18/1A/CD; 68HC08 9E; STM8 72/90/91/92). */
		MX_DPK_ALT,																			/**< Selects alternate instructions (SuperFX ALT1/ALT2/ALT3). */
		MX_DPK_FROM_TO,																		/**< Selects source and destination registers (SuperFX FROM/TO/WITH). */
		MX_DPK_SUFFIX,																		/**< A size suffix encoded as a prefix (eZ80 .SIS/.LIS/.SIL/.LIL). */
		MX_DPK_CONDITION,																	/**< Makes following instructions conditional (ARM IT). */
		MX_DPK_EXTEND,																		/**< Extends an operand (ARM A64 MOVPRFX, x86 APX). */
		MX_DPK_OTHER,																		/**< Specific to the instruction set. */
	};

	/** Kinds of encoding fields (MX_DIS_FIELD::ui8Kind). */
	enum MX_DIS_FIELD_KIND : uint8_t {
		MX_DFK_OPCODE,																		/**< Opcode. */
		MX_DFK_OPCODE_EXTENSION,															/**< Opcode extension (x86 ModRM.reg used as opcode). */
		MX_DFK_PREFIX,																		/**< Prefix. */
		MX_DFK_ESCAPE,																		/**< Opcode-map escape. */
		MX_DFK_MODRM,																		/**< x86 ModRM. */
		MX_DFK_SIB,																			/**< x86 SIB. */
		MX_DFK_REX,																			/**< x86 REX/REX2. */
		MX_DFK_VEX,																			/**< x86 VEX/XOP payload. */
		MX_DFK_EVEX,																		/**< x86 EVEX payload. */
		MX_DFK_DISPLACEMENT,																/**< Displacement. */
		MX_DFK_IMMEDIATE,																	/**< Immediate. */
		MX_DFK_IMMEDIATE2,																	/**< Second immediate (x86 ENTER). */
		MX_DFK_ADDRESS,																		/**< Absolute address. */
		MX_DFK_RELATIVE,																	/**< Branch displacement. */
		MX_DFK_SELECTOR,																	/**< Far selector or bank. */
		MX_DFK_CONDITION,																	/**< Condition code. */
		MX_DFK_REGISTER,																	/**< Register number. */
		MX_DFK_POSTBYTE,																	/**< Post byte (6809 indexed/TFR/EXG, 68HC12 indexed). */
		MX_DFK_DIRECT,																		/**< Zero-page/direct-page address. */
		MX_DFK_BIT,																			/**< Bit number. */
		MX_DFK_MASK,																		/**< Bit mask. */
		MX_DFK_SHIFT,																		/**< Shift type or amount. */
		MX_DFK_SIZE,																		/**< Operand size. */
		MX_DFK_MODE,																		/**< Addressing mode (68000 effective-address mode). */
		MX_DFK_EXTENSION_WORD,																/**< Extension word (68000 brief/full extension). */
		MX_DFK_PREDICATE,																	/**< Predicate. */
		MX_DFK_PARSE,																		/**< Packet parse bits (Hexagon). */
		MX_DFK_TEMPLATE,																	/**< Bundle template (IA-64). */
		MX_DFK_RESERVED,																	/**< Reserved bits. */
		MX_DFK_IGNORED,																		/**< Ignored bits. */
	};

	/** Kinds of relocatable spans (MX_DIS_FIXUP::ui8Kind). */
	enum MX_DIS_FIXUP_KIND : uint8_t {
		MX_DFX_ABSOLUTE,																	/**< Holds an absolute address (OllyDbg memfixup/fixupoffset). */
		MX_DFX_RELATIVE,																	/**< Holds a PC-relative displacement. */
		MX_DFX_IMMEDIATE,																	/**< Holds an immediate that may be an address (OllyDbg immfixup). */
		MX_DFX_HIGH,																		/**< Holds the high part of an address (MIPS LUI, PowerPC ADDIS). */
		MX_DFX_LOW,																			/**< Holds the low part of an address. */
		MX_DFX_SEGMENT,																		/**< Holds a segment or bank. */
	};

	/** Kinds of registers (MX_DIS_REGISTER::ui8Class). */
	enum MX_DIS_REGISTER_CLASS : uint8_t {
		MX_DRC_NONE,																		/**< None. */
		MX_DRC_GENERAL,																		/**< General-purpose. */
		MX_DRC_ACCUMULATOR,																	/**< Accumulator (6502 A, 6809 A/B/D). */
		MX_DRC_INDEX,																		/**< Index (6502 X/Y, Z80 IX/IY, 6809 X/Y). */
		MX_DRC_DATA,																		/**< Data (68000 D0-D7). */
		MX_DRC_ADDRESS,																		/**< Address (68000 A0-A7). */
		MX_DRC_SEGMENT,																		/**< Segment (x86 CS/DS/ES/SS/FS/GS). */
		MX_DRC_BANK,																		/**< Bank (65816 DBR/PBR, SuperFX ROMBR/RAMBR). */
		MX_DRC_DIRECT_PAGE,																	/**< Direct page (65816 D, 6809 DP). */
		MX_DRC_STACK_POINTER,																/**< Stack pointer. */
		MX_DRC_FRAME_POINTER,																/**< Frame pointer. */
		MX_DRC_LINK,																		/**< Link register. */
		MX_DRC_PROGRAM_COUNTER,																/**< Program counter/instruction pointer. */
		MX_DRC_STATUS,																		/**< Status/flags. */
		MX_DRC_FPU,																			/**< Floating point (x87 ST(i), MIPS FPRs). */
		MX_DRC_FPU_CONTROL,																	/**< Floating-point control and status. */
		MX_DRC_VECTOR,																		/**< Vector (XMM/YMM/ZMM, NEON, AltiVec, VFPU). */
		MX_DRC_VECTOR_CONTROL,																/**< Vector control and status (MXCSR, VSCR). */
		MX_DRC_MMX,																			/**< MMX. */
		MX_DRC_MASK,																		/**< Mask (AVX-512 k0-k7). */
		MX_DRC_PREDICATE,																	/**< Predicate (SVE P, IA-64 p, Hexagon P). */
		MX_DRC_TILE,																		/**< Tile/matrix (AMX, SME ZA). */
		MX_DRC_CONTROL,																		/**< Control (x86 CRx). */
		MX_DRC_DEBUG,																		/**< Debug (x86 DRx). */
		MX_DRC_TEST,																		/**< Test (x86 TRx). */
		MX_DRC_SYSTEM,																		/**< System/special (MSRs, CSRs, CP0, SPRs). */
		MX_DRC_COPROCESSOR,																	/**< Coprocessor. */
		MX_DRC_BOUND,																		/**< Bounds (MPX). */
		MX_DRC_DESCRIPTOR_TABLE,															/**< Descriptor-table register (GDTR, IDTR, LDTR, TR). */
		MX_DRC_SHADOW,																		/**< Alternate set (Z80 AF', BC', DE', HL'). */
		MX_DRC_HI_LO,																		/**< Multiply/divide result (MIPS HI/LO). */
		MX_DRC_CONDITION,																	/**< Condition register field (PowerPC CR0-CR7). */
		MX_DRC_COUNT,																		/**< Counter (PowerPC CTR, DSP loop counters). */
		MX_DRC_ZERO,																		/**< Hard-wired zero (MIPS $0, RISC-V x0, ARM XZR). */
		MX_DRC_REFRESH,																		/**< Memory refresh (Z80 R). */
		MX_DRC_INTERRUPT_VECTOR,															/**< Interrupt vector base (Z80 I). */
		MX_DRC_FILE,																		/**< Register file in data memory (PIC file registers, 8051 SFRs). */
		MX_DRC_VIRTUAL,																		/**< Virtual-machine local, argument, or operand-stack slot. */
	};

	/** Kinds of operands (MX_DIS_OPERAND::ui8Kind). */
	enum MX_DIS_OPERAND_KIND : uint8_t {
		MX_DOK_NONE,																		/**< No operand. */
		MX_DOK_REGISTER,																	/**< A register (MX_DIS_OPERAND::rRegister). */
		MX_DOK_IMMEDIATE,																	/**< An immediate (MX_DIS_OPERAND::ui64Value). */
		MX_DOK_MEMORY,																		/**< A memory reference (MX_DIS_OPERAND::mMemory). */
		MX_DOK_ADDRESS,																		/**< A code destination (MX_DIS_OPERAND::ui64Value), such as a relative branch target. */
		MX_DOK_FAR_ADDRESS,																	/**< A far address (MX_DIS_OPERAND::ui64Selector and MX_DIS_OPERAND::ui64Value). */
		MX_DOK_REGISTER_LIST,																/**< A set of registers (MX_DIS_OPERAND::ui64RegisterList, of MX_DIS_OPERAND::rRegister's class). */
		MX_DOK_CONDITION,																	/**< A condition code (MX_DIS_OPERAND::ui64Value holds an MX_DIS_CONDITION). */
		MX_DOK_BIT_NUMBER,																	/**< A bit number (MX_DIS_OPERAND::ui64Value). */
		MX_DOK_PORT,																		/**< An I/O port number (MX_DIS_OPERAND::ui64Value). */
		MX_DOK_OPTION,																		/**< A keyword option (barrier type, prefetch operation, system operation) in MX_DIS_OPERAND::ui64Value. */
		MX_DOK_ROUNDING,																	/**< A rounding mode or exception suppression (AVX-512 {rn-sae}). */
	};

	/** Features of operands (MX_DIS_OPERAND::ui32Flags). */
	enum MX_DIS_OPERAND_FLAGS : uint32_t {
		MX_DOF_IMPLICIT													= (1U << 0),		/**< Not written in assembly (OllyDbg pseudo-operands). */
		MX_DOF_SIGNED													= (1U << 1),		/**< The value is signed. */
		MX_DOF_SIGN_EXTENDED											= (1U << 2),		/**< The value is sign-extended from fewer bits. */
		MX_DOF_ZERO_EXTENDED											= (1U << 3),		/**< The value is zero-extended from fewer bits. */
		MX_DOF_SHIFT_COUNT												= (1U << 4),		/**< A shift count. */
		MX_DOF_BIT_COUNT												= (1U << 5),		/**< A bit count. */
		MX_DOF_JUMP_TARGET												= (1U << 6),		/**< Holds or points to a jump destination (OllyDbg MRJ). */
		MX_DOF_CALL_TARGET												= (1U << 7),		/**< Holds or points to a call destination. */
		MX_DOF_ADDRESS_ONLY												= (1U << 8),		/**< Memory is not accessed; only the address is used (LEA, OllyDbg MMA). */
		MX_DOF_FAR_POINTER												= (1U << 9),		/**< Memory holds a far pointer (LES, OllyDbg MML/MMS). */
		MX_DOF_DESCRIPTOR												= (1U << 10),		/**< Memory holds a descriptor (LGDT, OllyDbg MM6). */
		MX_DOF_PAIR														= (1U << 11),		/**< Memory holds two adjacent values (BOUND, OllyDbg MMB). */
		MX_DOF_STRING_SOURCE											= (1U << 12),		/**< String source (OllyDbg MSO). */
		MX_DOF_STRING_DESTINATION										= (1U << 13),		/**< String destination (OllyDbg MDE). */
		MX_DOF_TABLE_LOOKUP												= (1U << 14),		/**< Table lookup (XLAT, OllyDbg MXL). */
		MX_DOF_STACK													= (1U << 15),		/**< A stack slot. */
		MX_DOF_FPU_STACK												= (1U << 16),		/**< An FPU stack register. */
		MX_DOF_ACCUMULATOR												= (1U << 17),		/**< The accumulator (OllyDbg RAC, PAC). */
		MX_DOF_RELOCATABLE												= (1U << 18),		/**< Covered by a relocatable span (see MX_DIS_INSTRUCTION::fFixups). */
		MX_DOF_ZERO														= (1U << 19),		/**< The constant is zero (OllyDbg zeroconst). */
		MX_DOF_INDEXED													= (1U << 20),		/**< The address uses registers (OllyDbg indexed). */
		MX_DOF_CONSTANT_ADDRESS											= (1U << 21),		/**< The address is constant. */
		MX_DOF_SIZE_EXPLICIT											= (1U << 22),		/**< The size must be written (OllyDbg C_EXPL). */
		MX_DOF_BROADCAST												= (1U << 23),		/**< One element is broadcast (AVX-512 {1toN}). */
		MX_DOF_MASKED													= (1U << 24),		/**< Masked by MX_DIS_OPERAND::rMask. */
		MX_DOF_ZEROING													= (1U << 25),		/**< Masked-out elements are zeroed ({z}). */
		MX_DOF_WRITEBACK												= (1U << 26),		/**< The base register is updated (ARM !). */
		MX_DOF_NEGATED													= (1U << 27),		/**< The value is negated (ARM -Rm). */
		MX_DOF_LONG														= (1U << 28),		/**< A long (24-bit/far) form (65816 long addressing). */
		MX_DOF_VXD														= (1U << 29),		/**< A VxD service number (OllyDbg VXD). */
		MX_DOF_SWITCH_TABLE												= (1U << 30),		/**< Memory may be a switch table (OllyDbg jmptable). */
		MX_DOF_DESTINATION												= (1U << 31),		/**< The destination operand. */
	};

	/** Access to an operand (MX_DIS_OPERAND::ui8Access). */
	enum MX_DIS_ACCESS : uint8_t {
		MX_DAS_NONE														= 0,				/**< Not accessed. */
		MX_DAS_READ														= (1U << 0),		/**< Read. */
		MX_DAS_WRITE													= (1U << 1),		/**< Written. */
		MX_DAS_READ_WRITE												= MX_DAS_READ | MX_DAS_WRITE,	/**< Read and written. */
		MX_DAS_CONDITIONAL_READ											= (1U << 2),		/**< Read only under a condition. */
		MX_DAS_CONDITIONAL_WRITE										= (1U << 3),		/**< Written only under a condition (CMOVcc). */
	};

	/** Kinds of data (MX_DIS_OPERAND::ui8DataKind).  Covers OllyDbg's DEC_xxx and DECR_xxx. */
	enum MX_DIS_DATA_KIND : uint8_t {
		MX_DDK_UNKNOWN,																		/**< Unknown. */
		MX_DDK_INT,																			/**< Signed integer. */
		MX_DDK_UINT,																		/**< Unsigned integer (or of no particular signedness). */
		MX_DDK_BOOL,																		/**< A bit or Boolean. */
		MX_DDK_FLOAT8,																		/**< 8-bit float (E4M3/E5M2). */
		MX_DDK_FLOAT16,																		/**< IEEE half. */
		MX_DDK_BFLOAT16,																	/**< bfloat16. */
		MX_DDK_FLOAT32,																		/**< IEEE single (DEC_FLOAT4). */
		MX_DDK_FLOAT64,																		/**< IEEE double (DEC_FLOAT8). */
		MX_DDK_FLOAT80,																		/**< x87 extended (DEC_FLOAT10). */
		MX_DDK_FLOAT128,																	/**< IEEE quadruple. */
		MX_DDK_FLOAT_OTHER,																	/**< A non-IEEE float (MBF, VAX, IBM hexadecimal, 68881 packed decimal). */
		MX_DDK_FLOAT_3DNOW,																	/**< 3DNow! pair of singles (DEC_3DNOW). */
		MX_DDK_BCD_PACKED,																	/**< Packed BCD (x87 80-bit BCD, DEC_TBYTE). */
		MX_DDK_BCD_UNPACKED,																/**< Unpacked BCD. */
		MX_DDK_FIXED_POINT,																	/**< Fixed point (DSP fractional). */
		MX_DDK_POINTER,																		/**< Near pointer (data address). */
		MX_DDK_CODE_POINTER,																/**< Code address. */
		MX_DDK_FAR_POINTER,																	/**< Far pointer (selector and offset, DEC_FWORD). */
		MX_DDK_DESCRIPTOR,																	/**< Descriptor-table pseudo-descriptor. */
		MX_DDK_FPU_ENVIRONMENT,																/**< FPU environment (FLDENV). */
		MX_DDK_FPU_STATE,																	/**< FPU state (FSAVE). */
		MX_DDK_EXTENDED_STATE,																/**< Extended state (FXSAVE, XSAVE). */
		MX_DDK_STRING_ASCII,																/**< Zero-terminated ASCII (DEC_STRING). */
		MX_DDK_STRING_UTF16,																/**< Zero-terminated UTF-16 (DEC_UNICODE). */
		MX_DDK_SEGMENT,																		/**< Segment selector (DECR_SEG). */
		MX_DDK_BLOCK,																		/**< A block of bytes of no particular type. */
	};

	/** Features of memory references (MX_DIS_MEMORY::ui32Flags). */
	enum MX_DIS_MEMORY_FLAGS : uint32_t {
		MX_DMF_BASE														= (1U << 0),		/**< Has a base register. */
		MX_DMF_INDEX													= (1U << 1),		/**< Has an index register. */
		MX_DMF_DISPLACEMENT												= (1U << 2),		/**< Has a displacement. */
		MX_DMF_ABSOLUTE													= (1U << 3),		/**< A direct (absolute) address. */
		MX_DMF_PC_RELATIVE												= (1U << 4),		/**< Relative to the program counter (x86-64 RIP-relative). */
		MX_DMF_STACK_RELATIVE											= (1U << 5),		/**< Relative to the stack pointer (65816 sr,S). */
		MX_DMF_DIRECT_PAGE												= (1U << 6),		/**< Zero-page/direct-page address. */
		MX_DMF_LONG														= (1U << 7),		/**< A long address including the bank (65816 al, [dp]). */
		MX_DMF_INDIRECT													= (1U << 8),		/**< The address is read from memory (6502 (zp),Y, 68020 memory indirect). */
		MX_DMF_PRE_INDEXED												= (1U << 9),		/**< Indexed before the indirection (6502 (zp,X)). */
		MX_DMF_POST_INDEXED												= (1U << 10),		/**< Indexed after the indirection (6502 (zp),Y). */
		MX_DMF_PRE_INCREMENT											= (1U << 11),		/**< The base is incremented before the access. */
		MX_DMF_PRE_DECREMENT											= (1U << 12),		/**< The base is decremented before the access (68000 -(An)). */
		MX_DMF_POST_INCREMENT											= (1U << 13),		/**< The base is incremented after the access (68000 (An)+). */
		MX_DMF_POST_DECREMENT											= (1U << 14),		/**< The base is decremented after the access. */
		MX_DMF_WRAPS_PAGE												= (1U << 15),		/**< The address wraps within its page (6502 zp,X). */
		MX_DMF_WRAPS_BANK												= (1U << 16),		/**< The address wraps within its bank. */
		MX_DMF_SEGMENT_OVERRIDE											= (1U << 17),		/**< The segment is overridden. */
		MX_DMF_DEFAULT_SEGMENT											= (1U << 18),		/**< MX_DIS_MEMORY::rSegment is the default segment. */
		MX_DMF_BIT_ADDRESS												= (1U << 19),		/**< Addresses a bit (8051 bit space, PIC bit of a file register). */
		MX_DMF_IO_SPACE													= (1U << 20),		/**< In the I/O address space. */
		MX_DMF_INDEX_EXTENDED											= (1U << 21),		/**< The index is sign- or zero-extended (ARM UXTW/SXTW; see MX_DIS_OPERAND::sShift). */
		MX_DMF_INDEX_SHIFTED											= (1U << 22),		/**< The index is shifted (ARM LSL; see MX_DIS_OPERAND::sShift). */
		MX_DMF_MODULO													= (1U << 23),		/**< Circular (modulo) addressing. */
		MX_DMF_BIT_REVERSED												= (1U << 24),		/**< Bit-reversed addressing (FFT). */
		MX_DMF_VECTOR_INDEX												= (1U << 25),		/**< The index is a vector (gather/scatter, VSIB). */
		MX_DMF_MULTIPLE													= (1U << 26),		/**< Accesses several consecutive locations (LDM, MOVEM, LDP). */
		MX_DMF_ALIGNMENT_HINT											= (1U << 27),		/**< Has an alignment hint (NEON :128). */
		MX_DMF_ADDRESS_KNOWN											= (1U << 28),		/**< MX_DIS_MEMORY::ui64Address holds the effective address. */
		MX_DMF_OUTER_DISPLACEMENT										= (1U << 29),		/**< Has an outer displacement (68020 memory indirect). */
	};

	/** Kinds of shifts and extensions of a register operand (MX_DIS_SHIFT::ui8Kind). */
	enum MX_DIS_SHIFT_KIND : uint8_t {
		MX_DSH_NONE,																		/**< None. */
		MX_DSH_LSL,																			/**< Logical shift left. */
		MX_DSH_LSR,																			/**< Logical shift right. */
		MX_DSH_ASR,																			/**< Arithmetic shift right. */
		MX_DSH_ROR,																			/**< Rotate right. */
		MX_DSH_RRX,																			/**< Rotate right through carry by one. */
		MX_DSH_MSL,																			/**< Shift left inserting ones (ARM MSL). */
		MX_DSH_UXTB,																		/**< Zero-extend a byte. */
		MX_DSH_UXTH,																		/**< Zero-extend a halfword. */
		MX_DSH_UXTW,																		/**< Zero-extend a word. */
		MX_DSH_UXTX,																		/**< Zero-extend a doubleword. */
		MX_DSH_SXTB,																		/**< Sign-extend a byte. */
		MX_DSH_SXTH,																		/**< Sign-extend a halfword. */
		MX_DSH_SXTW,																		/**< Sign-extend a word. */
		MX_DSH_SXTX,																		/**< Sign-extend a doubleword. */
	};

	/** Assembly syntaxes (MX_DIS_FORMAT_OPTIONS::ui32Syntax, MX_DIS_ASM_OPTIONS::ui32Syntax). */
	enum MX_DIS_SYNTAX : uint32_t {
		MX_DSY_NATIVE,																		/**< The syntax of the manufacturer's manuals. */
		MX_DSY_INTEL_MASM,																	/**< Intel syntax as MASM writes it (OllyDbg MASM). */
		MX_DSY_INTEL_NASM,																	/**< Intel syntax as NASM/YASM write it. */
		MX_DSY_INTEL_FASM,																	/**< Intel syntax as FASM writes it. */
		MX_DSY_INTEL_IDEAL,																	/**< TASM Ideal mode (OllyDbg ideal). */
		MX_DSY_HLA,																			/**< High Level Assembly (OllyDbg HLA). */
		MX_DSY_ATT,																			/**< AT&T/GNU as syntax. */
		MX_DSY_GO,																			/**< Go/Plan 9 assembler syntax. */
		MX_DSY_ARM_UAL,																		/**< ARM Unified Assembler Language. */
		MX_DSY_ARM_DIVIDED,																	/**< Pre-UAL ARM syntax. */
		MX_DSY_MOTOROLA,																	/**< Motorola syntax (68000, 6800, 6809). */
		MX_DSY_MIT,																			/**< MIT syntax (68000 GNU as). */
		MX_DSY_ZILOG,																		/**< Zilog syntax (Z80, Z8000). */
		MX_DSY_INTEL_8080,																	/**< Intel 8080 mnemonics (also for the Z80 subset). */
		MX_DSY_MOS,																			/**< MOS/WDC syntax (6502 family). */
		MX_DSY_GNU,																			/**< GNU as conventions for RISC instruction sets (MIPS, PowerPC, SPARC, RISC-V). */
		MX_DSY_LLVM,																		/**< LLVM MC conventions. */
		MX_DSY_DEBUG,																		/**< Minimal debugger style (MS-DOS DEBUG, monitor programs). */
	};

	/** Number bases (MX_DIS_FORMAT_OPTIONS::ui8Radix). */
	enum MX_DIS_RADIX : uint8_t {
		MX_DRX_HEX,																			/**< Hexadecimal. */
		MX_DRX_DECIMAL,																		/**< Decimal. */
		MX_DRX_OCTAL,																		/**< Octal. */
		MX_DRX_BINARY,																		/**< Binary. */
		MX_DRX_AUTO,																		/**< Decimal for small values, hexadecimal otherwise. */
	};

	/** How hexadecimal numbers are marked (MX_DIS_FORMAT_OPTIONS::ui8HexStyle). */
	enum MX_DIS_HEX_STYLE : uint8_t {
		MX_DHS_C,																			/**< 0x1F. */
		MX_DHS_SUFFIX_H,																	/**< 1Fh (with a leading 0 if the first digit is a letter: 0FFh). */
		MX_DHS_DOLLAR,																		/**< $1F (Motorola, MOS). */
		MX_DHS_AMPERSAND,																	/**< &1F (Acorn). */
		MX_DHS_HASH_DOLLAR,																	/**< #$1F for immediates, $1F otherwise (6502). */
		MX_DHS_NONE,																		/**< 1F (no marking). */
	};

	/** How binary numbers are marked (MX_DIS_FORMAT_OPTIONS::ui8BinaryStyle). */
	enum MX_DIS_BINARY_STYLE : uint8_t {
		MX_DBS_C,																			/**< 0b101. */
		MX_DBS_PERCENT,																		/**< %101 (Motorola, MOS). */
		MX_DBS_SUFFIX_B,																	/**< 101b. */
	};

	/** How octal numbers are marked (MX_DIS_FORMAT_OPTIONS::ui8OctalStyle). */
	enum MX_DIS_OCTAL_STYLE : uint8_t {
		MX_DOS_C,																			/**< 0o17. */
		MX_DOS_LEADING_ZERO,																/**< 017. */
		MX_DOS_AT,																			/**< @17 (Motorola). */
		MX_DOS_SUFFIX_Q,																	/**< 17q. */
		MX_DOS_SUFFIX_O,																	/**< 17o. */
	};

	/** Letter case (MX_DIS_FORMAT_OPTIONS::ui8MnemonicCase and friends). */
	enum MX_DIS_CASE : uint8_t {
		MX_DCA_UPPER,																		/**< UPPER. */
		MX_DCA_LOWER,																		/**< lower. */
		MX_DCA_AS_DEFINED,																	/**< As the instruction set defines it. */
	};

	/** How branch destinations are shown (MX_DIS_FORMAT_OPTIONS::ui8BranchStyle). */
	enum MX_DIS_BRANCH_STYLE : uint8_t {
		MX_DBR_ABSOLUTE,																	/**< The destination address. */
		MX_DBR_RELATIVE,																	/**< Relative to the instruction ($+5). */
		MX_DBR_DISPLACEMENT,																/**< The encoded displacement. */
	};

	/** When memory sizes are shown (MX_DIS_FORMAT_OPTIONS::ui8SizeKeywords). */
	enum MX_DIS_SIZE_KEYWORDS : uint8_t {
		MX_DSK_AMBIGUOUS,																	/**< Only when the operands do not tell the size. */
		MX_DSK_ALWAYS,																		/**< Always (OllyDbg showmemsize). */
		MX_DSK_NEVER,																		/**< Never. */
	};

	/** Preferred names of conditions with two names (MX_DIS_FORMAT_OPTIONS::ui8ConditionNames). */
	enum MX_DIS_CONDITION_NAMES : uint8_t {
		MX_DCN_COMPARE,																		/**< Names for comparisons (JE, JB, BHS). */
		MX_DCN_FLAGS,																		/**< Names for flags (JZ, JC, BCS). */
	};

	/** Register names (MX_DIS_FORMAT_OPTIONS::ui8RegisterNames). */
	enum MX_DIS_REGISTER_NAMES : uint8_t {
		MX_DRN_ABI,																			/**< ABI names (MIPS $t0, ARM sp, RISC-V a0). */
		MX_DRN_NUMERIC,																		/**< Numbers (MIPS $8, ARM r13, RISC-V x10). */
	};

	/** Options of formatters (MX_DIS_FORMAT_OPTIONS::ui64Flags).  Covers OllyDbg's display globals. */
	enum MX_DIS_FORMAT_FLAGS : uint64_t {
		MX_DFO_TAB_ARGUMENTS											= (1ULL << 0),		/**< Align operands at MX_DIS_FORMAT_OPTIONS::ui8OperandColumn (OllyDbg tabarguments). */
		MX_DFO_SPACE_AFTER_COMMA										= (1ULL << 1),		/**< Space after commas (OllyDbg extraspace). */
		MX_DFO_SPACES_IN_ADDRESSES										= (1ULL << 2),		/**< Spaces around operators in memory references. */
		MX_DFO_DEFAULT_SEGMENTS											= (1ULL << 3),		/**< Show default segments (OllyDbg putdefseg). */
		MX_DFO_PTR														= (1ULL << 4),		/**< Show PTR after size keywords. */
		MX_DFO_NEAR														= (1ULL << 5),		/**< Show NEAR (OllyDbg shownear). */
		MX_DFO_SHORT													= (1ULL << 6),		/**< Show SHORT. */
		MX_DFO_SHORT_STRING_FORMS										= (1ULL << 7),		/**< Short forms of string instructions (MOVSB rather than MOVS BYTE PTR [EDI], [ESI]; OllyDbg shortstringcmds). */
		MX_DFO_SIZE_SENSITIVE											= (1ULL << 8),		/**< Size-sensitive mnemonics (PUSHAD rather than PUSHA; OllyDbg sizesens). */
		MX_DFO_SYMBOLS													= (1ULL << 9),		/**< Show symbols for addresses (OllyDbg symbolic). */
		MX_DFO_COMMENTS													= (1ULL << 10),		/**< Make comments. */
		MX_DFO_IMPLICIT_OPERANDS										= (1ULL << 11),		/**< Show implicit operands. */
		MX_DFO_PSEUDO_INSTRUCTIONS										= (1ULL << 12),		/**< Use pseudo-instructions and aliases (MIPS NOP, ARM POP, RISC-V LI). */
		MX_DFO_SCALE_ONE												= (1ULL << 13),		/**< Show scales of 1. */
		MX_DFO_NEGATIVE_DISPLACEMENTS									= (1ULL << 14),		/**< Show negative displacements with a minus sign. */
		MX_DFO_PC_RELATIVE_AS_ABSOLUTE									= (1ULL << 15),		/**< Show PC-relative memory as the absolute address. */
		MX_DFO_FPU_ST0													= (1ULL << 16),		/**< Write ST(0) rather than ST (OllyDbg 2 simplifiedst off). */
		MX_DFO_HIGHLIGHT_OPERANDS										= (1ULL << 17),		/**< Make tokens for each operand. */
		MX_DFO_DUMP														= (1ULL << 18),		/**< Make the hexadecimal dump. */
		MX_DFO_DUMP_SPACES												= (1ULL << 19),		/**< Separate the bytes of the dump with spaces. */
		MX_DFO_DUMP_FIELDS												= (1ULL << 20),		/**< Separate the encoding fields of the dump (OllyDbg "8B45 08"). */
		MX_DFO_ADDRESS													= (1ULL << 21),		/**< Show the address of the instruction. */
		MX_DFO_CYCLES													= (1ULL << 22),		/**< Show cycle counts in comments. */
		MX_DFO_FLAGS													= (1ULL << 23),		/**< Show affected flags in comments. */
		MX_DFO_SIZE_SUFFIXES											= (1ULL << 24),		/**< Size suffixes on mnemonics (AT&T movl, Motorola move.l). */
		MX_DFO_ACCUMULATOR_OPERAND										= (1ULL << 25),		/**< Write the accumulator operand (6502 ASL A rather than ASL). */
		MX_DFO_IMMEDIATE_MARK											= (1ULL << 26),		/**< Mark immediates (#, $). */
		MX_DFO_ADDRESS_SIZE_MARKS										= (1ULL << 27),		/**< Mark address sizes (65816 <, !, >; 68000 .w/.l on absolute addresses). */
		MX_DFO_LEADING_ZEROS											= (1ULL << 28),		/**< Pad numbers to the size of their field. */
		MX_DFO_JUMP_HINTS												= (1ULL << 29),		/**< Show branch hints. */
		MX_DFO_UNDOCUMENTED_NAMES										= (1ULL << 30),		/**< Name undocumented opcodes rather than writing them as data. */
		MX_DFO_DIGIT_SEPARATORS											= (1ULL << 31),		/**< Separate groups of digits (see MX_DIS_FORMAT_OPTIONS::ui8DigitGroup). */
		MX_DFO_SIGNED_IMMEDIATES										= (1ULL << 32),		/**< Show signed immediates as negative numbers. */
		MX_DFO_STRING_COMMENTS											= (1ULL << 33),		/**< Show strings that addresses point to in comments. */
		MX_DFO_VALUE_COMMENTS											= (1ULL << 34),		/**< Show values that memory operands point to in comments (needs memory). */
		MX_DFO_DECORATORS												= (1ULL << 35),		/**< Show EVEX decorators ({k1}{z}, {1to16}, {rn-sae}). */
	};

	/** Kinds of text tokens (MX_DIS_TOKEN::ui8Kind). */
	enum MX_DIS_TOKEN_KIND : uint8_t {
		MX_DTK_TEXT,																		/**< Other text (spaces). */
		MX_DTK_ADDRESS_COLUMN,																/**< The address of the instruction. */
		MX_DTK_DUMP,																		/**< The hexadecimal dump. */
		MX_DTK_PREFIX,																		/**< A prefix. */
		MX_DTK_MNEMONIC,																	/**< The mnemonic. */
		MX_DTK_SUFFIX,																		/**< A mnemonic suffix (size, condition). */
		MX_DTK_REGISTER,																	/**< A register. */
		MX_DTK_IMMEDIATE,																	/**< An immediate. */
		MX_DTK_ADDRESS,																		/**< An address. */
		MX_DTK_SYMBOL,																		/**< A symbol. */
		MX_DTK_MEMORY_OPEN,																	/**< The start of a memory reference ([ or (). */
		MX_DTK_MEMORY_CLOSE,																/**< The end of a memory reference (] or )). */
		MX_DTK_SIZE_KEYWORD,																/**< A size keyword (DWORD PTR). */
		MX_DTK_SEGMENT,																		/**< A segment. */
		MX_DTK_OPERATOR,																	/**< An operator (+, -, *). */
		MX_DTK_SEPARATOR,																	/**< A separator (,). */
		MX_DTK_CONDITION,																	/**< A condition. */
		MX_DTK_KEYWORD,																		/**< Another keyword (SHORT, NEAR, FAR, LSL). */
		MX_DTK_DECORATOR,																	/**< A decorator ({k1}, {z}). */
		MX_DTK_FLOAT,																		/**< A floating-point number. */
		MX_DTK_STRING,																		/**< A string. */
		MX_DTK_COMMENT,																		/**< A comment. */
		MX_DTK_ERROR,																		/**< Text describing an error. */
	};

	/** Highlighting of tokens (MX_DIS_TOKEN::ui8Highlight), after OllyDbg 2's hilite modes. */
	enum MX_DIS_HIGHLIGHT : uint8_t {
		MX_DHL_PLAIN,																		/**< Plain. */
		MX_DHL_JUMP,																		/**< Jumps. */
		MX_DHL_CALL,																		/**< Calls. */
		MX_DHL_RETURN,																		/**< Returns. */
		MX_DHL_STACK,																		/**< Pushes and pops. */
		MX_DHL_MEMORY,																		/**< Memory references. */
		MX_DHL_FPU,																			/**< Floating point. */
		MX_DHL_VECTOR,																		/**< Vector. */
		MX_DHL_SYSTEM,																		/**< System and privileged. */
		MX_DHL_IO,																			/**< I/O. */
		MX_DHL_SUSPICIOUS,																	/**< Undocumented, rare, or dangerous. */
		MX_DHL_BAD,																			/**< Errors. */
		MX_DHL_FILLER,																		/**< Padding. */
	};

	/** Errors of assemblers (MX_DIS_ASM_ERROR::ui32Code). */
	enum MX_DIS_ASM_ERRORS : uint32_t {
		MX_DAE_NONE,																		/**< No error. */
		MX_DAE_SYNTAX,																		/**< Syntax error. */
		MX_DAE_UNKNOWN_MNEMONIC,															/**< Unknown mnemonic. */
		MX_DAE_BAD_OPERAND,																	/**< Invalid operand. */
		MX_DAE_OPERAND_COUNT,																/**< Wrong number of operands. */
		MX_DAE_RANGE,																		/**< A constant is out of range. */
		MX_DAE_TARGET_RANGE,																/**< A branch destination is out of range. */
		MX_DAE_SIZE_AMBIGUOUS,																/**< The operand size cannot be told. */
		MX_DAE_SIZE_MISMATCH,																/**< The operand sizes do not match. */
		MX_DAE_UNSUPPORTED,																	/**< Not supported in the current mode or by the CPU model. */
		MX_DAE_UNKNOWN_SYMBOL,																/**< Unknown symbol. */
		MX_DAE_NOT_ACCEPTED,																/**< Uses a feature not accepted by MX_DIS_ASM_OPTIONS::ui32Accept. */
		MX_DAE_INTERNAL,																	/**< Internal error. */
		MX_DAE_NO_DESCRIPTOR,																/**< No operand descriptor of the program has the masks and swizzles needed (PICA200). */
	};

	/** Features of assembled encodings (MX_DIS_ASM_MODEL::ui32Flags). */
	enum MX_DIS_ASM_FLAGS : uint32_t {
		MX_DAF_SHORT													= (1U << 0),		/**< A short form (8-bit displacement or immediate). */
		MX_DAF_LONG														= (1U << 1),		/**< A long form. */
		MX_DAF_PREFERRED												= (1U << 2),		/**< The encoding assemblers normally choose. */
		MX_DAF_WILDCARDS												= (1U << 3),		/**< MX_DIS_ASM_MODEL::ui8Mask has cleared bits (for searches). */
		MX_DAF_NONSTANDARD												= (1U << 4),		/**< A non-standard encoding. */
		MX_DAF_RELATIVE													= (1U << 5),		/**< Holds a relative branch (see MX_DIS_ASM_MODEL::ui8JumpSize). */
		MX_DAF_RELOCATABLE												= (1U << 6),		/**< Holds an absolute address. */
	};


	// == Types.
	/** Properties of an instruction set. */
	struct MX_DIS_ISA_INFO {
		uint32_t													ui32Architecture = MX_DA_UNKNOWN;	/**< The instruction set (MX_DIS_ARCHITECTURE). */
		uint32_t													ui32Flags = 0;		/**< MX_DIS_ISA_FLAGS. */
		uint16_t													ui16Family = MX_DF_UNKNOWN;	/**< MX_DIS_FAMILY. */
		uint8_t														ui8Endian = MX_DE_NONE;		/**< MX_DIS_ENDIAN of instructions. */
		uint8_t														ui8UnitBits = 8;	/**< Bits in one instruction unit (8 for byte-coded instruction sets). */
		uint8_t														ui8MinUnits = 1;	/**< The fewest units in an instruction. */
		uint8_t														ui8MaxUnits = 0;	/**< The most units in an instruction (0 if not bounded). */
		uint8_t														ui8Alignment = 1;	/**< The alignment of instructions, in bytes. */
		uint8_t														ui8AddressBits = 0;	/**< Bits in a code address (0 if unknown). */
		uint8_t														ui8DataBits = 0;	/**< Bits in a general register (0 if not applicable). */
		uint8_t														ui8DelaySlots = 0;	/**< Delay slots after branches. */
	};

	/** A register. */
	struct MX_DIS_REGISTER {
		uint32_t													ui32Id = MX_DV_NO_REGISTER;	/**< The register's ID within its instruction set, or MX_DV_NO_REGISTER. */
		uint32_t													ui32Parent = MX_DV_NO_REGISTER;	/**< The ID of the full register this one is part of (AL is part of RAX), or ui32Id. */
		uint16_t													ui16SizeBits = 0;	/**< The size, in bits. */
		uint16_t													ui16OffsetBits = 0;	/**< The position in the parent, in bits (AH: 8). */
		uint16_t													ui16Index = 0;		/**< The number within its class (R13: 13). */
		uint8_t														ui8Class = MX_DRC_NONE;	/**< MX_DIS_REGISTER_CLASS. */
		uint8_t														ui8Bank = 0;		/**< The register bank, window, or shadow set. */


		// == Functions.
		/**
		 * Determines whether this is a register.
		 *
		 * \return Returns true if ui32Id is not MX_DV_NO_REGISTER.
		 **/
		inline bool													Valid() const { return ui32Id != MX_DV_NO_REGISTER; }
	};

	/** A shift or extension applied to a register operand or to an index register. */
	struct MX_DIS_SHIFT {
		MX_DIS_REGISTER												rAmount;			/**< The register holding the amount, if shifting by a register. */
		uint8_t														ui8Kind = MX_DSH_NONE;	/**< MX_DIS_SHIFT_KIND. */
		uint8_t														ui8Amount = 0;		/**< The amount, if constant. */
	};

	/** A memory reference. */
	struct MX_DIS_MEMORY {
		MX_DIS_REGISTER												rBase;				/**< The base register. */
		MX_DIS_REGISTER												rIndex;				/**< The index register. */
		MX_DIS_REGISTER												rSegment;			/**< The segment or bank register. */
		int64_t														i64Displacement = 0;	/**< The constant part of the address (OllyDbg adrconst/opconst/memconst). */
		int64_t														i64OuterDisplacement = 0;	/**< The outer displacement (68020 memory indirect). */
		uint64_t													ui64Address = 0;	/**< The effective address, if MX_DMF_ADDRESS_KNOWN. */
		uint64_t													ui64Segment = 0;	/**< A constant segment, selector, or bank (65816 bank byte). */
		uint32_t													ui32Flags = 0;		/**< MX_DIS_MEMORY_FLAGS. */
		uint16_t													ui16AddressBits = 0;	/**< The address size, in bits. */
		uint8_t														ui8Scale = 0;		/**< The scale of the index (0 for none). */
		uint8_t														ui8DisplacementBytes = 0;	/**< Bytes encoding the displacement (OllyDbg 2 exactsize). */
		uint8_t														ui8Increment = 0;	/**< The amount of pre/post increment or decrement. */
		uint8_t														ui8Alignment = 0;	/**< An alignment hint, in bytes. */
	};

	/** An operand. */
	struct MX_DIS_OPERAND {
		MX_DIS_REGISTER												rRegister;			/**< The register (MX_DOK_REGISTER), or the first register and class (MX_DOK_REGISTER_LIST). */
		MX_DIS_MEMORY												mMemory;			/**< The memory reference (MX_DOK_MEMORY). */
		MX_DIS_SHIFT												sShift;				/**< A shift or extension of rRegister or of mMemory.rIndex. */
		MX_DIS_REGISTER												rMask;				/**< The mask register (MX_DOF_MASKED). */
		uint64_t													ui64Value = 0;		/**< The immediate, destination, bit number, port, condition, or option. */
		uint64_t													ui64Selector = 0;	/**< The selector or bank (MX_DOK_FAR_ADDRESS; OllyDbg selector). */
		uint64_t													ui64RegisterList = 0;	/**< The registers (MX_DOK_REGISTER_LIST), one bit per MX_DIS_REGISTER::ui16Index. */
		uint32_t													ui32Flags = 0;		/**< MX_DIS_OPERAND_FLAGS (OllyDbg 2 features). */
		uint32_t													ui32SizeBits = 0;	/**< The size of the data, in bits (OllyDbg 2 opsize). */
		uint32_t													ui32ElementBits = 0;	/**< The size of each element, in bits (OllyDbg 2 granularity). */
		uint16_t													ui16Elements = 0;	/**< The number of elements (vectors). */
		int16_t														i16Lane = -1;		/**< The selected element, or -1. */
		uint8_t														ui8Kind = MX_DOK_NONE;	/**< MX_DIS_OPERAND_KIND. */
		uint8_t														ui8Access = MX_DAS_NONE;	/**< MX_DIS_ACCESS. */
		uint8_t														ui8DataKind = MX_DDK_UNKNOWN;	/**< MX_DIS_DATA_KIND (OllyDbg memtype). */
		uint8_t														ui8ValueBytes = 0;	/**< Bytes encoding ui64Value (OllyDbg 2 exactsize). */
		uint8_t														ui8EncodedOffset = 0;	/**< The offset of the operand's main encoding field. */
		uint8_t														ui8EncodedBytes = 0;	/**< The size of the operand's main encoding field. */
		uint8_t														ui8Broadcast = 0;	/**< The broadcast factor (MX_DOF_BROADCAST). */
		uint8_t														ui8Rounding = 0;	/**< The rounding mode (MX_DOK_ROUNDING), specific to the instruction set. */
	};

	/** A prefix. */
	struct MX_DIS_PREFIX {
		uint32_t													ui32Value = 0;		/**< The value (the prefix bytes, or the segment register ID of MX_DPK_SEGMENT). */
		uint8_t														ui8Kind = MX_DPK_NONE;	/**< MX_DIS_PREFIX_KIND. */
		uint8_t														ui8Offset = 0;		/**< The offset in the instruction. */
		uint8_t														ui8Bytes = 0;		/**< The size, in bytes. */
		bool														bIgnored = false;	/**< True if the prefix has no effect. */
	};

	/** An encoding field. */
	struct MX_DIS_FIELD {
		uint16_t													ui16BitOffset = 0;	/**< The first bit, counted from the start of the instruction (bit 0 is the most significant bit of byte 0). */
		uint16_t													ui16Bits = 0;		/**< The number of bits. */
		uint8_t														ui8Kind = MX_DFK_OPCODE;	/**< MX_DIS_FIELD_KIND. */
		uint8_t														ui8Operand = MX_DV_NO_OPERAND;	/**< The operand the field belongs to, or MX_DV_NO_OPERAND. */
	};

	/** A span holding an address that a loader may relocate. */
	struct MX_DIS_FIXUP {
		uint8_t														ui8Offset = 0;		/**< The offset in the instruction (OllyDbg fixupoffset). */
		uint8_t														ui8Bytes = 0;		/**< The size, in bytes (OllyDbg fixupsize). */
		uint8_t														ui8Kind = MX_DFX_ABSOLUTE;	/**< MX_DIS_FIXUP_KIND. */
		uint8_t														ui8Operand = MX_DV_NO_OPERAND;	/**< The operand, or MX_DV_NO_OPERAND. */
	};

	/** Timing. */
	struct MX_DIS_TIMING {
		uint16_t													ui16Cycles = 0;		/**< Cycles in the usual case. */
		uint16_t													ui16CyclesMax = 0;	/**< Cycles in the worst case. */
		uint16_t													ui16BranchTaken = 0;	/**< Extra cycles when a branch is taken. */
		uint16_t													ui16PageCross = 0;	/**< Extra cycles when a page boundary is crossed. */
		uint16_t													ui16PerIteration = 0;	/**< Cycles of each repetition (block and repeated instructions). */
		uint16_t													ui16Decimal = 0;	/**< Extra cycles in decimal mode (65C02). */
		uint16_t													ui16Latency = 0;	/**< Latency (pipelined CPUs). */
		uint16_t													ui16Throughput100 = 0;	/**< Reciprocal throughput, in hundredths of a cycle. */
		uint8_t														ui8MemoryReads = 0;	/**< Memory reads (to add wait states). */
		uint8_t														ui8MemoryWrites = 0;	/**< Memory writes (to add wait states). */
		uint8_t														ui8MicroOps = 0;	/**< Micro-operations. */
		bool														bKnown = false;		/**< True if the timing is known. */
	};

	/** What is known of the CPU (for effective addresses, destinations, and EvaluateCondition()). */
	struct MX_DIS_CPU_STATE {
		uint64_t													ui64Registers[64] = {};	/**< Register values, by MX_DIS_REGISTER::ui32Id (IDs below 64). */
		uint64_t													ui64Known = 0;		/**< One bit per ui64Registers[] value that is known. */
		uint64_t													ui64Flags = 0;		/**< MX_DIS_STATUS_FLAGS that are set. */
		uint64_t													ui64FlagsKnown = 0;	/**< MX_DIS_STATUS_FLAGS whose values are known. */
		uint64_t													ui64Pc = 0;			/**< The program counter. */
	};

	/** Where and how an instruction is decoded. */
	struct MX_DIS_CONTEXT {
		uint64_t													ui64Address = 0;	/**< The address of the first byte (OllyDbg ip). */
		uint64_t													ui64SegmentBase = 0;	/**< The base of the code segment or bank (x86 CS base, 65816 PBR << 16). */
		uint64_t													ui64Extensions[4] = {};	/**< Enabled extensions, one bit each, numbered by the instruction set (all 0: all enabled). */
		const MX_DIS_CPU_STATE *									pcsState = nullptr;	/**< What is known of the CPU, or nullptr. */
		uint32_t													ui32Architecture = MX_DA_UNKNOWN;	/**< The instruction set (MX_DIS_ARCHITECTURE). */
		uint32_t													ui32Model = 0;		/**< The CPU model, numbered by the instruction set (0: the most capable). */
		uint32_t													ui32Mode = 0;		/**< MX_DIS_MODE. */
		uint32_t													ui32ItState = 0;	/**< ARM IT state, or other conditional-execution state. */
		uint16_t													ui16DirectPage = 0;	/**< The direct page (65816 D, 6809 DP << 8). */
		uint8_t														ui8DataBank = 0;	/**< The data bank (65816 DBR). */
		uint8_t														ui8BundleSlot = 0;	/**< The slot within a packet or bundle. */
	};

	/** Decoder options (after OllyDbg's acceptance globals). */
	struct MX_DIS_DECODE_OPTIONS {
		uint32_t													ui32Accept = MX_DAC_ALL;	/**< MX_DIS_ACCEPT. */
		uint8_t														ui8Level = MX_DDL_FULL;	/**< MX_DIS_DECODE_LEVEL. */
		uint8_t														ui8TargetOs = MX_DTO_WINDOWS_NT;	/**< MX_DIS_TARGET_OS. */
	};

	/** A decoded instruction (OllyDbg t_disasm without the text; see MX_DIS_TEXT). */
	struct MX_DIS_INSTRUCTION {
		uint64_t													ui64Address = 0;	/**< The address of the first byte (OllyDbg ip). */
		uint64_t													ui64NextAddress = 0;	/**< The address of the next instruction. */
		uint64_t													ui64Groups = 0;		/**< MX_DIS_GROUPS (OllyDbg cmdtype). */
		uint64_t													ui64Warnings = 0;	/**< MX_DIS_WARNINGS (OllyDbg warnings). */
		uint64_t													ui64Prefixes = 0;	/**< One bit (1 << MX_DIS_PREFIX_KIND) per kind of prefix present (OllyDbg 2 prefixes). */
		uint64_t													ui64FlagsRead = 0;	/**< MX_DIS_STATUS_FLAGS read. */
		uint64_t													ui64FlagsWritten = 0;	/**< MX_DIS_STATUS_FLAGS written. */
		uint64_t													ui64FlagsSet = 0;	/**< MX_DIS_STATUS_FLAGS always set to 1. */
		uint64_t													ui64FlagsCleared = 0;	/**< MX_DIS_STATUS_FLAGS always set to 0. */
		uint64_t													ui64FlagsUndefined = 0;	/**< MX_DIS_STATUS_FLAGS left undefined. */
		uint64_t													ui64Targets[MX_DL_MAX_TARGETS] = {};	/**< Known control-flow destinations (OllyDbg jmpconst/jmpaddr). */
		uint64_t													ui64TableAddress = 0;	/**< The possible address of a switch table (OllyDbg jmptable), or 0. */
		int64_t														i64StackChange = 0;	/**< The change of the stack pointer, in bytes (OllyDbg 2 stackinc), if bStackKnown. */
		uint32_t													ui32Architecture = MX_DA_UNKNOWN;	/**< The instruction set (MX_DIS_ARCHITECTURE). */
		uint32_t													ui32Mnemonic = 0;	/**< The mnemonic, numbered by the instruction set. */
		uint32_t													ui32Form = 0;		/**< The encoding form, numbered by the instruction set (to assemble it back). */
		uint32_t													ui32Opcode = 0;		/**< The opcode. */
		uint32_t													ui32Extension = 0;	/**< The extension that adds the instruction, numbered by the instruction set (0: base). */
		uint32_t													ui32Errors = MX_DER_NONE;	/**< MX_DIS_ERRORS (OllyDbg error). */
		uint32_t													ui32FlowFlags = 0;	/**< MX_DIS_FLOW_FLAGS. */
		uint32_t													ui32Effects = 0;	/**< MX_DIS_EFFECTS. */
		uint32_t													ui32Mode = 0;		/**< The MX_DIS_MODE the instruction was decoded in. */
		uint32_t													ui32ModeAfter = 0;	/**< The MX_DIS_MODE after the instruction, if known (MX_DEF_MODE_CHANGE). */
		MX_DIS_TIMING												tTiming;			/**< Timing. */
		MX_DIS_PREFIX												pPrefixes[MX_DL_MAX_PREFIXES];	/**< The prefixes, in order. */
		MX_DIS_OPERAND												oOperands[MX_DL_MAX_OPERANDS];	/**< The operands, explicit first (OllyDbg 2 op[]). */
		MX_DIS_REGISTER												rRead[MX_DL_MAX_REGISTERS];	/**< Registers read, explicitly or implicitly (OllyDbg 2 uses). */
		MX_DIS_REGISTER												rWritten[MX_DL_MAX_REGISTERS];	/**< Registers written, explicitly or implicitly (OllyDbg 2 modifies). */
		MX_DIS_FIELD												fFields[MX_DL_MAX_FIELDS];	/**< Encoding fields. */
		MX_DIS_FIXUP												fFixups[MX_DL_MAX_FIXUPS];	/**< Relocatable spans (OllyDbg fixupoffset/fixupsize, memfixup/immfixup). */
		uint8_t														ui8Bytes[MX_DL_MAX_BYTES] = {};	/**< The bytes of the instruction. */
		uint8_t														ui8Size = 0;		/**< The length, in bytes (OllyDbg 2 size). */
		uint8_t														ui8Units = 0;		/**< The length, in instruction units. */
		uint8_t														ui8Flow = MX_DFL_NONE;	/**< MX_DIS_FLOW. */
		uint8_t														ui8Condition = MX_DC_ALWAYS;	/**< MX_DIS_CONDITION of a conditional instruction. */
		uint8_t														ui8RawCondition = 0;	/**< The condition as encoded. */
		uint8_t														ui8OperandCount = 0;	/**< Operands in oOperands. */
		uint8_t														ui8ExplicitOperands = 0;	/**< Operands written in assembly (the rest are implicit). */
		uint8_t														ui8PrefixCount = 0;	/**< Prefixes in pPrefixes (OllyDbg nprefix). */
		uint8_t														ui8ReadCount = 0;	/**< Registers in rRead. */
		uint8_t														ui8WrittenCount = 0;	/**< Registers in rWritten. */
		uint8_t														ui8FieldCount = 0;	/**< Fields in fFields. */
		uint8_t														ui8FixupCount = 0;	/**< Spans in fFixups. */
		uint8_t														ui8TargetCount = 0;	/**< Destinations in ui64Targets. */
		uint8_t														ui8OpcodeOffset = 0;	/**< The offset of the opcode (after the prefixes). */
		uint8_t														ui8OpcodeBytes = 0;	/**< The size of the opcode. */
		uint8_t														ui8DelaySlots = 0;	/**< Delay slots that follow. */
		uint8_t														ui8BundleSlot = 0;	/**< The slot within a packet or bundle. */
		uint8_t														ui8BundleSlots = 0;	/**< The slots in the packet or bundle (0 if not in one). */
		uint8_t														ui8Level = MX_DDL_LENGTH;	/**< The MX_DIS_DECODE_LEVEL reached. */
		bool														bStackKnown = false;	/**< True if i64StackChange is known. */


		// == Functions.
		/**
		 * Determines whether the instruction was decoded without errors.
		 *
		 * \return Returns true if ui32Errors is MX_DER_NONE.
		 **/
		inline bool													Valid() const { return ui32Errors == MX_DER_NONE; }

		/**
		 * Determines whether the instruction changes the flow of execution.
		 *
		 * \return Returns true if ui8Flow is not MX_DFL_NONE.
		 **/
		inline bool													IsFlow() const { return ui8Flow != MX_DFL_NONE; }

		/**
		 * Determines whether the instruction is conditional.
		 *
		 * \return Returns true if ui8Condition is not MX_DC_ALWAYS.
		 **/
		inline bool													IsConditional() const { return ui8Condition != MX_DC_ALWAYS; }

		/**
		 * Determines whether the instruction has a prefix of a given kind.
		 *
		 * \param _ui8Kind The MX_DIS_PREFIX_KIND.
		 * \return Returns true if the instruction has the prefix.
		 **/
		inline bool													HasPrefix( uint8_t _ui8Kind ) const { return _ui8Kind < 64 && (ui64Prefixes & (1ULL << _ui8Kind)) != 0; }

		/**
		 * Finds the first operand of a given kind.
		 *
		 * \param _ui8Kind The MX_DIS_OPERAND_KIND.
		 * \return Returns the index of the operand, or MX_DV_NO_OPERAND.
		 **/
		inline uint8_t												FindOperand( uint8_t _ui8Kind ) const {
			for ( uint8_t I = 0; I < ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
				if ( oOperands[I].ui8Kind == _ui8Kind ) { return I; }
			}
			return uint8_t( MX_DV_NO_OPERAND );
		}
	};

	/** A span of formatted text. */
	struct MX_DIS_TOKEN {
		uint32_t													ui32Start = 0;		/**< The first character. */
		uint32_t													ui32Length = 0;		/**< The number of characters. */
		uint8_t														ui8Kind = MX_DTK_TEXT;	/**< MX_DIS_TOKEN_KIND. */
		uint8_t														ui8Highlight = MX_DHL_PLAIN;	/**< MX_DIS_HIGHLIGHT (OllyDbg 2 mask). */
		uint8_t														ui8Operand = MX_DV_NO_OPERAND;	/**< The operand, or MX_DV_NO_OPERAND. */
	};

	/** Formatted text of an instruction (the text parts of OllyDbg t_disasm). */
	struct MX_DIS_TEXT {
		std::wstring												wsText;				/**< The instruction (OllyDbg result). */
		std::wstring												wsDump;				/**< The hexadecimal dump (OllyDbg dump). */
		std::wstring												wsComment;			/**< The comment (OllyDbg comment). */
		std::vector<MX_DIS_TOKEN>									vTokens;			/**< The tokens of wsText. */


		// == Functions.
		/**
		 * Empties the text.
		 **/
		inline void													Clear() {
			wsText.clear();
			wsDump.clear();
			wsComment.clear();
			vTokens.clear();
		}
	};

	/** Formatter options (after OllyDbg's display globals). */
	struct MX_DIS_FORMAT_OPTIONS {
		uint64_t													ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_PTR | MX_DFO_SHORT_STRING_FORMS | MX_DFO_SIZE_SENSITIVE | MX_DFO_SYMBOLS |
			MX_DFO_COMMENTS | MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_PC_RELATIVE_AS_ABSOLUTE | MX_DFO_HIGHLIGHT_OPERANDS | MX_DFO_DUMP | MX_DFO_IMMEDIATE_MARK |
			MX_DFO_DECORATORS;															/**< MX_DIS_FORMAT_FLAGS. */
		uint32_t													ui32Syntax = MX_DSY_NATIVE;	/**< MX_DIS_SYNTAX. */
		uint32_t													ui32Dialect = 0;	/**< The assembler dialect within the syntax, numbered by the formatter. */
		int32_t														i32NegativeLimit = -16384;	/**< Constants from this value to -1 are shown as negative (OllyDbg NEGLIMIT). */
		wchar_t														wcDigitSeparator = L'\'';	/**< The digit separator (MX_DFO_DIGIT_SEPARATORS). */
		uint8_t														ui8Radix = MX_DRX_HEX;	/**< MX_DIS_RADIX. */
		uint8_t														ui8HexStyle = MX_DHS_SUFFIX_H;	/**< MX_DIS_HEX_STYLE. */
		uint8_t														ui8BinaryStyle = MX_DBS_C;	/**< MX_DIS_BINARY_STYLE. */
		uint8_t														ui8OctalStyle = MX_DOS_C;	/**< MX_DIS_OCTAL_STYLE. */
		uint8_t														ui8MnemonicCase = MX_DCA_UPPER;	/**< MX_DIS_CASE of mnemonics (OllyDbg lowercase). */
		uint8_t														ui8RegisterCase = MX_DCA_UPPER;	/**< MX_DIS_CASE of registers. */
		uint8_t														ui8KeywordCase = MX_DCA_UPPER;	/**< MX_DIS_CASE of keywords. */
		uint8_t														ui8HexCase = MX_DCA_UPPER;	/**< MX_DIS_CASE of hexadecimal digits. */
		uint8_t														ui8BranchStyle = MX_DBR_ABSOLUTE;	/**< MX_DIS_BRANCH_STYLE. */
		uint8_t														ui8SizeKeywords = MX_DSK_AMBIGUOUS;	/**< MX_DIS_SIZE_KEYWORDS (OllyDbg showmemsize). */
		uint8_t														ui8ConditionNames = MX_DCN_COMPARE;	/**< MX_DIS_CONDITION_NAMES. */
		uint8_t														ui8RegisterNames = MX_DRN_ABI;	/**< MX_DIS_REGISTER_NAMES. */
		uint8_t														ui8OperandColumn = 8;	/**< The column of the operands (MX_DFO_TAB_ARGUMENTS). */
		uint8_t														ui8MinHexDigits = 0;	/**< The fewest hexadecimal digits shown. */
		uint8_t														ui8DigitGroup = 4;	/**< Digits per group (MX_DFO_DIGIT_SEPARATORS). */
		uint8_t														ui8AutoDecimalMax = 9;	/**< The largest value MX_DRX_AUTO shows in decimal. */
		uint8_t														ui8MaxDumpBytes = 16;	/**< The most bytes in the dump. */
	};

	/** Assembler options (after OllyDbg Assemble() parameters). */
	struct MX_DIS_ASM_OPTIONS {
		uint32_t													ui32Accept = MX_DAC_ALL;	/**< MX_DIS_ACCEPT. */
		uint32_t													ui32Syntax = MX_DSY_NATIVE;	/**< MX_DIS_SYNTAX of the input. */
		uint32_t													ui32Dialect = 0;	/**< The assembler dialect within the syntax. */
		uint8_t														ui8ConstantSize = 0;	/**< The preferred size of constants, in bytes (0: smallest; OllyDbg constsize). */
		bool														bAllForms = true;	/**< Make every encoding rather than only the preferred one (OllyDbg attempt). */
		bool														bWildcards = false;	/**< Accept wildcards (ANY, R32, CONST) for searching. */
	};

	/** An assembled encoding (OllyDbg t_asmmodel). */
	struct MX_DIS_ASM_MODEL {
		int64_t														i64JumpOffset = 0;	/**< The destination relative to the instruction (OllyDbg jmpoffset). */
		uint32_t													ui32Form = 0;		/**< The encoding form, numbered by the instruction set. */
		uint32_t													ui32Flags = 0;		/**< MX_DIS_ASM_FLAGS. */
		uint8_t														ui8Code[MX_DL_MAX_BYTES] = {};	/**< The bytes (OllyDbg code). */
		uint8_t														ui8Mask[MX_DL_MAX_BYTES] = {};	/**< The bits that must match (OllyDbg mask). */
		uint8_t														ui8Size = 0;		/**< The length, in bytes (OllyDbg length). */
		uint8_t														ui8JumpSize = 0;	/**< The size of a relative destination, in bytes (OllyDbg jmpsize). */
		uint8_t														ui8JumpPosition = 0;	/**< The offset of a relative destination (OllyDbg jmppos). */
		uint8_t														ui8ConstantSize = 0;	/**< The size of the constant used, in bytes. */
	};

	/** A name for a run of registers (the uniforms, inputs, and outputs a PICA200 shader binary names). */
	struct MX_DIS_REGISTER_ALIAS {
		std::wstring												wsName;				/**< The name. */
		uint32_t													ui32First = 0;		/**< The first register ID. */
		uint32_t													ui32Last = 0;		/**< The last register ID (ui32First for one register). */
		uint64_t													ui64CodeStart = 0;	/**< The first address of the code the name applies to. */
		uint64_t													ui64CodeEnd = 0;	/**< One past the last address of the code the name applies to (0: code that no other name's range covers). */
	};

	/** Data a decoder needs beyond the bytes it decodes, supplied by the source of a space. */
	struct MX_DIS_DECODER_DATA {
		std::vector<uint32_t>										vWords;				/**< Words for the decoder (PICA200: the operand descriptors). */
		std::vector<MX_DIS_REGISTER_ALIAS>							vAliases;			/**< Names of registers. */
		bool														bPresent = false;	/**< True if the source supplied the data. */
	};

	/** An assembler error. */
	struct MX_DIS_ASM_ERROR {
		uint32_t													ui32Code = MX_DAE_NONE;	/**< MX_DIS_ASM_ERRORS. */
		uint32_t													ui32Column = 0;		/**< The first character of the error. */
		uint32_t													ui32Length = 0;		/**< The number of characters of the error. */
	};

}	// namespace mx
