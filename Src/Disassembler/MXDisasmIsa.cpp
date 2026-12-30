#include "MXDisasmIsa.h"

#include <algorithm>


namespace mx {

	namespace {

		constexpr uint32_t											ui32Var = MX_DIF_VARIABLE_LENGTH;
		constexpr uint32_t											ui32ModeLen = MX_DIF_MODE_LENGTH;
		constexpr uint32_t											ui32Delay = MX_DIF_DELAY_SLOTS;
		constexpr uint32_t											ui32Annul = MX_DIF_ANNULLED_SLOTS;
		constexpr uint32_t											ui32Pred = MX_DIF_PREDICATED;
		constexpr uint32_t											ui32Flags = MX_DIF_STATUS_FLAGS;
		constexpr uint32_t											ui32Borrow = MX_DIF_CARRY_IS_BORROW;
		constexpr uint32_t											ui32Packets = MX_DIF_PACKETS;
		constexpr uint32_t											ui32Seg = MX_DIF_SEGMENTED;
		constexpr uint32_t											ui32Harvard = MX_DIF_HARVARD;
		constexpr uint32_t											ui32WordAddr = MX_DIF_WORD_ADDRESSED;
		constexpr uint32_t											ui32Inter = MX_DIF_INTERWORKING;
		constexpr uint32_t											ui32Stack = MX_DIF_STACK_MACHINE;
		constexpr uint32_t											ui32Virtual = MX_DIF_VIRTUAL;
		constexpr uint32_t											ui32Undoc = MX_DIF_UNDOCUMENTED;
		constexpr uint32_t											ui32LoadStore = MX_DIF_LOAD_STORE;
		constexpr uint32_t											ui32Acc = MX_DIF_ACCUMULATOR;
		constexpr uint32_t											ui32Dp = MX_DIF_DIRECT_PAGE;
		constexpr uint32_t											ui32PcReg = MX_DIF_PC_IS_REGISTER;
		constexpr uint32_t											ui32Windows = MX_DIF_REGISTER_WINDOWS;
		constexpr uint32_t											ui32Zero = MX_DIF_ZERO_REGISTER;
		constexpr uint32_t											ui32Priv = MX_DIF_PRIVILEGE_LEVELS;
		constexpr uint32_t											ui32Fpu = MX_DIF_FPU;
		constexpr uint32_t											ui32Simd = MX_DIF_SIMD;
		constexpr uint32_t											ui32Dec = MX_DIF_DECIMAL_MODE;
		constexpr uint32_t											ui32Shadow = MX_DIF_SHADOW_REGISTERS;
		constexpr uint32_t											ui32Units = MX_DIF_UNITS_NOT_BYTES;

		/** The instruction sets, in the order of MX_DIS_ARCHITECTURE. */
		const MX_DIS_ISA_INFO										g_diiIsas[] = {
			{ MX_DA_X86_16,			ui32Var | ui32ModeLen | ui32Flags | ui32Borrow | ui32Seg | ui32Priv | ui32Fpu,				MX_DF_X86,				MX_DE_LITTLE,		8,		1,	15,	1,	20,		16,		0 },
			{ MX_DA_X86_32,			ui32Var | ui32ModeLen | ui32Flags | ui32Borrow | ui32Seg | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_X86,				MX_DE_LITTLE,		8,		1,	15,	1,	32,		32,		0 },
			{ MX_DA_X86_64,			ui32Var | ui32ModeLen | ui32Flags | ui32Borrow | ui32Seg | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_X86,				MX_DE_LITTLE,		8,		1,	15,	1,	64,		64,		0 },
			{ MX_DA_V30,			ui32Var | ui32ModeLen | ui32Flags | ui32Borrow | ui32Seg,									MX_DF_X86,				MX_DE_LITTLE,		8,		1,	15,	1,	20,		16,		0 },

			{ MX_DA_8080,			ui32Var | ui32Flags | ui32Borrow | ui32Acc,													MX_DF_8080,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_8085,			ui32Var | ui32Flags | ui32Borrow | ui32Acc,													MX_DF_8080,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_Z80,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Undoc | ui32Shadow,						MX_DF_8080,				MX_DE_LITTLE,		8,		1,	4,	1,	16,		8,		0 },
			{ MX_DA_Z180,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Shadow,									MX_DF_8080,				MX_DE_LITTLE,		8,		1,	4,	1,	16,		8,		0 },
			{ MX_DA_EZ80,			ui32Var | ui32ModeLen | ui32Flags | ui32Borrow | ui32Acc | ui32Shadow,						MX_DF_8080,				MX_DE_LITTLE,		8,		1,	6,	1,	24,		24,		0 },
			{ MX_DA_R800,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Undoc | ui32Shadow,						MX_DF_8080,				MX_DE_LITTLE,		8,		1,	4,	1,	16,		8,		0 },
			{ MX_DA_SM83,			ui32Var | ui32Flags | ui32Borrow | ui32Acc,													MX_DF_8080,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },

			{ MX_DA_6502,			ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Undoc | ui32Dec,								MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_2A03,			ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Undoc,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_65C02,			ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Dec,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_R65C02,			ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Dec,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_W65C02S,		ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Dec,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_65CE02,			ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Dec,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_HUC6280,		ui32Var | ui32Flags | ui32Acc | ui32Dp | ui32Dec,											MX_DF_6502,				MX_DE_LITTLE,		8,		1,	7,	1,	16,		8,		0 },
			{ MX_DA_65816,			ui32Var | ui32ModeLen | ui32Flags | ui32Acc | ui32Dp | ui32Dec | ui32Seg,					MX_DF_6502,				MX_DE_LITTLE,		8,		1,	4,	1,	24,		16,		0 },
			{ MX_DA_SPC700,			ui32Var | ui32Flags | ui32Acc | ui32Dp,														MX_DF_6502,				MX_DE_LITTLE,		8,		1,	3,	1,	16,		8,		0 },

			{ MX_DA_6800,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_6801,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_6805,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_68HC08,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	4,	1,	16,		8,		0 },
			{ MX_DA_6809,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	5,	1,	16,		8,		0 },
			{ MX_DA_HD6309,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	5,	1,	16,		8,		0 },
			{ MX_DA_68HC11,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	5,	1,	16,		8,		0 },
			{ MX_DA_68HC12,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Dp,										MX_DF_6800,				MX_DE_BIG,			8,		1,	6,	1,	16,		8,		0 },

			{ MX_DA_68000,			ui32Var | ui32Flags | ui32Borrow | ui32Priv,												MX_DF_68K,				MX_DE_BIG,			16,		1,	5,	2,	24,		32,		0 },
			{ MX_DA_68010,			ui32Var | ui32Flags | ui32Borrow | ui32Priv,												MX_DF_68K,				MX_DE_BIG,			16,		1,	5,	2,	24,		32,		0 },
			{ MX_DA_68020,			ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Fpu,										MX_DF_68K,				MX_DE_BIG,			16,		1,	11,	2,	32,		32,		0 },
			{ MX_DA_68030,			ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Fpu,										MX_DF_68K,				MX_DE_BIG,			16,		1,	11,	2,	32,		32,		0 },
			{ MX_DA_68040,			ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Fpu,										MX_DF_68K,				MX_DE_BIG,			16,		1,	11,	2,	32,		32,		0 },
			{ MX_DA_68060,			ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Fpu,										MX_DF_68K,				MX_DE_BIG,			16,		1,	11,	2,	32,		32,		0 },
			{ MX_DA_CPU32,			ui32Var | ui32Flags | ui32Borrow | ui32Priv,												MX_DF_68K,				MX_DE_BIG,			16,		1,	11,	2,	32,		32,		0 },
			{ MX_DA_COLDFIRE,		ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Fpu,										MX_DF_68K,				MX_DE_BIG,			16,		1,	3,	2,	32,		32,		0 },

			{ MX_DA_8048,			ui32Var | ui32Flags | ui32Acc | ui32Harvard,												MX_DF_MICROCONTROLLER,	MX_DE_NONE,			8,		1,	2,	1,	12,		8,		0 },
			{ MX_DA_8051,			ui32Var | ui32Flags | ui32Borrow | ui32Acc | ui32Harvard,									MX_DF_MICROCONTROLLER,	MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_F8,				ui32Var | ui32Flags | ui32Acc,																MX_DF_MICROCONTROLLER,	MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_CDP1802,		ui32Var | ui32Flags | ui32Acc,																MX_DF_MICROCONTROLLER,	MX_DE_BIG,			8,		1,	3,	1,	16,		8,		0 },
			{ MX_DA_CP1610,			ui32Var | ui32Flags | ui32Units | ui32WordAddr,												MX_DF_MICROCONTROLLER,	MX_DE_NONE,			10,		1,	3,	1,	16,		16,		0 },
			{ MX_DA_TMS9900,		ui32Var | ui32Flags | ui32Priv,																MX_DF_MICROCONTROLLER,	MX_DE_BIG,			16,		1,	3,	2,	16,		16,		0 },
			{ MX_DA_2650,			ui32Var | ui32Flags | ui32Acc,																MX_DF_MICROCONTROLLER,	MX_DE_BIG,			8,		1,	3,	1,	15,		8,		0 },
			{ MX_DA_UPD7810,		ui32Var | ui32Flags | ui32Acc,																MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		8,		1,	4,	1,	16,		8,		0 },
			{ MX_DA_UPD7725,		ui32Flags | ui32Harvard | ui32WordAddr | ui32Units,											MX_DF_DSP,				MX_DE_NONE,			24,		1,	1,	1,	11,		16,		0 },
			{ MX_DA_TLCS900H,		ui32Var | ui32Flags | ui32Borrow | ui32Priv,												MX_DF_CISC,				MX_DE_LITTLE,		8,		1,	0,	1,	24,		32,		0 },
			{ MX_DA_S1C88,			ui32Var | ui32Flags,																		MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		8,		1,	0,	1,	0,		8,		0 },
			{ MX_DA_SUPERFX,		ui32Var | ui32Flags | ui32Delay,															MX_DF_RISC,				MX_DE_LITTLE,		8,		1,	4,	1,	16,		16,		1 },
			{ MX_DA_SCU_DSP,		ui32Packets | ui32Harvard | ui32WordAddr | ui32Units,										MX_DF_DSP,				MX_DE_BIG,			32,		1,	1,	1,	8,		32,		0 },
			{ MX_DA_JAGUAR_RISC,	ui32Var | ui32Flags | ui32Delay | ui32LoadStore,											MX_DF_RISC,				MX_DE_BIG,			16,		1,	3,	2,	24,		32,		1 },
			{ MX_DA_V810,			ui32Var | ui32Flags | ui32Borrow | ui32LoadStore | ui32Zero | ui32Fpu,						MX_DF_RISC,				MX_DE_LITTLE,		16,		1,	2,	2,	32,		32,		0 },
			{ MX_DA_V850,			ui32Var | ui32Flags | ui32Borrow | ui32LoadStore | ui32Zero,								MX_DF_RISC,				MX_DE_LITTLE,		16,		1,	0,	2,	32,		32,		0 },
			{ MX_DA_CHIP8,			ui32Var | ui32Virtual,																		MX_DF_VIRTUAL,			MX_DE_BIG,			8,		2,	4,	1,	16,		8,		0 },

			{ MX_DA_SH1,			ui32Flags | ui32Delay | ui32LoadStore | ui32Priv,											MX_DF_SUPERH,			MX_DE_BI_BIG,		16,		1,	1,	2,	32,		32,		1 },
			{ MX_DA_SH2,			ui32Flags | ui32Delay | ui32LoadStore | ui32Priv,											MX_DF_SUPERH,			MX_DE_BI_BIG,		16,		1,	1,	2,	32,		32,		1 },
			{ MX_DA_SH3,			ui32Flags | ui32Delay | ui32LoadStore | ui32Priv,											MX_DF_SUPERH,			MX_DE_BI_BIG,		16,		1,	1,	2,	32,		32,		1 },
			{ MX_DA_SH4,			ui32Flags | ui32Delay | ui32LoadStore | ui32Priv | ui32Fpu | ui32Simd,						MX_DF_SUPERH,			MX_DE_BI_LITTLE,	16,		1,	1,	2,	32,		32,		1 },
			{ MX_DA_H8_300,			ui32Var | ui32Flags | ui32Borrow,															MX_DF_SUPERH,			MX_DE_BIG,			16,		1,	2,	2,	16,		16,		0 },
			{ MX_DA_H8S,			ui32Var | ui32Flags | ui32Borrow | ui32Priv,												MX_DF_SUPERH,			MX_DE_BIG,			16,		1,	5,	2,	24,		32,		0 },

			{ MX_DA_MIPS_I,			ui32Delay | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,									MX_DF_MIPS,				MX_DE_BI_LITTLE,	32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_MIPS_II,		ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,						MX_DF_MIPS,				MX_DE_BI_BIG,		32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_MIPS_III,		ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,						MX_DF_MIPS,				MX_DE_BI_BIG,		32,		1,	1,	4,	64,		64,		1 },
			{ MX_DA_MIPS_IV,		ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,						MX_DF_MIPS,				MX_DE_BI_BIG,		32,		1,	1,	4,	64,		64,		1 },
			{ MX_DA_MIPS32,			ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,			MX_DF_MIPS,				MX_DE_BI_BIG,		32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_MIPS64,			ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,			MX_DF_MIPS,				MX_DE_BI_BIG,		32,		1,	1,	4,	64,		64,		1 },
			{ MX_DA_R5900,			ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,			MX_DF_MIPS,				MX_DE_LITTLE,		32,		1,	1,	4,	32,		128,	1 },
			{ MX_DA_ALLEGREX,		ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,			MX_DF_MIPS,				MX_DE_LITTLE,		32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_N64_RSP,		ui32Delay | ui32LoadStore | ui32Zero | ui32Simd | ui32Harvard,								MX_DF_MIPS,				MX_DE_BIG,			32,		1,	1,	4,	12,		32,		1 },
			{ MX_DA_PS2_VU,			ui32Packets | ui32Harvard | ui32Fpu | ui32Simd,												MX_DF_MIPS,				MX_DE_LITTLE,		64,		1,	1,	8,	0,		128,	1 },
			{ MX_DA_MIPS16,			ui32Var | ui32Delay | ui32LoadStore | ui32Inter,											MX_DF_MIPS,				MX_DE_BI_BIG,		16,		1,	2,	2,	32,		32,		1 },
			{ MX_DA_MICROMIPS,		ui32Var | ui32Delay | ui32LoadStore | ui32Zero | ui32Inter | ui32Priv | ui32Fpu,				MX_DF_MIPS,				MX_DE_BI_BIG,		16,		1,	2,	2,	32,		32,		1 },

			{ MX_DA_PPC32,			ui32Flags | ui32LoadStore | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_POWERPC,			MX_DE_BI_BIG,		32,		1,	1,	4,	32,		32,		0 },
			{ MX_DA_PPC64,			ui32Flags | ui32LoadStore | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_POWERPC,			MX_DE_BI_BIG,		32,		1,	1,	4,	64,		64,		0 },
			{ MX_DA_GEKKO,			ui32Flags | ui32LoadStore | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_POWERPC,			MX_DE_BIG,			32,		1,	1,	4,	32,		32,		0 },
			{ MX_DA_XENON,			ui32Flags | ui32LoadStore | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_POWERPC,			MX_DE_BIG,			32,		1,	1,	4,	64,		64,		0 },
			{ MX_DA_CELL_SPU,		ui32LoadStore | ui32Simd,																	MX_DF_POWERPC,			MX_DE_BIG,			32,		1,	1,	4,	18,		128,	0 },
			{ MX_DA_PPC_VLE,		ui32Var | ui32Flags | ui32LoadStore | ui32Priv | ui32Fpu,									MX_DF_POWERPC,			MX_DE_BIG,			16,		1,	2,	2,	32,		32,		0 },

			{ MX_DA_ARM_A26,		ui32Pred | ui32Flags | ui32LoadStore | ui32PcReg | ui32Priv,								MX_DF_ARM,				MX_DE_LITTLE,		32,		1,	1,	4,	26,		32,		0 },
			{ MX_DA_ARM_A32,		ui32Pred | ui32Flags | ui32LoadStore | ui32PcReg | ui32Inter | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_ARM,			MX_DE_BI_LITTLE,	32,		1,	1,	4,	32,		32,		0 },
			{ MX_DA_ARM_T16,		ui32Var | ui32Flags | ui32LoadStore | ui32Inter,											MX_DF_ARM,				MX_DE_BI_LITTLE,	16,		1,	2,	2,	32,		32,		0 },
			{ MX_DA_ARM_T32,		ui32Var | ui32Pred | ui32Flags | ui32LoadStore | ui32Inter | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_ARM,				MX_DE_BI_LITTLE,	16,		1,	2,	2,	32,		32,		0 },
			{ MX_DA_ARM_A64,		ui32Flags | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,						MX_DF_ARM,				MX_DE_BI_LITTLE,	32,		1,	1,	4,	64,		64,		0 },

			{ MX_DA_SPARC_V8,		ui32Delay | ui32Annul | ui32Flags | ui32Borrow | ui32LoadStore | ui32Windows | ui32Zero | ui32Priv | ui32Fpu,	MX_DF_RISC,	MX_DE_BIG,	32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_SPARC_V9,		ui32Delay | ui32Annul | ui32Flags | ui32Borrow | ui32LoadStore | ui32Windows | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_RISC,	MX_DE_BIG,	32,	1,	1,	4,	64,		64,		1 },
			{ MX_DA_ALPHA,			ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,												MX_DF_RISC,				MX_DE_LITTLE,		32,		1,	1,	4,	64,		64,		0 },
			{ MX_DA_PA_RISC,		ui32Delay | ui32Annul | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,						MX_DF_RISC,				MX_DE_BIG,			32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_IA64,			ui32Packets | ui32Pred | ui32LoadStore | ui32Windows | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,	MX_DF_RISC,		MX_DE_LITTLE,		128,	1,	1,	16,	64,		64,		0 },
			{ MX_DA_M88K,			ui32Delay | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu,									MX_DF_RISC,				MX_DE_BIG,			32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_RISCV32,		ui32Var | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,							MX_DF_RISC,				MX_DE_LITTLE,		16,		1,	2,	2,	32,		32,		0 },
			{ MX_DA_RISCV64,		ui32Var | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,							MX_DF_RISC,				MX_DE_LITTLE,		16,		1,	2,	2,	64,		64,		0 },
			{ MX_DA_RISCV128,		ui32Var | ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,							MX_DF_RISC,				MX_DE_LITTLE,		16,		1,	2,	2,	128,	128,	0 },
			{ MX_DA_LOONGARCH32,	ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_RISC,				MX_DE_LITTLE,		32,		1,	1,	4,	32,		32,		0 },
			{ MX_DA_LOONGARCH64,	ui32LoadStore | ui32Zero | ui32Priv | ui32Fpu | ui32Simd,									MX_DF_RISC,				MX_DE_LITTLE,		32,		1,	1,	4,	64,		64,		0 },
			{ MX_DA_OPENRISC,		ui32Flags | ui32Delay | ui32LoadStore | ui32Zero | ui32Priv,								MX_DF_RISC,				MX_DE_BIG,			32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_XTENSA,			ui32Var | ui32LoadStore | ui32Windows | ui32Priv,											MX_DF_RISC,				MX_DE_BI_LITTLE,	8,		2,	3,	1,	32,		32,		0 },
			{ MX_DA_HEXAGON,		ui32Packets | ui32Pred | ui32LoadStore,														MX_DF_RISC,				MX_DE_LITTLE,		32,		1,	4,	4,	32,		32,		0 },
			{ MX_DA_NIOS2,			ui32LoadStore | ui32Zero | ui32Priv,														MX_DF_RISC,				MX_DE_LITTLE,		32,		1,	1,	4,	32,		32,		0 },
			{ MX_DA_MICROBLAZE,		ui32Flags | ui32Delay | ui32LoadStore | ui32Zero,											MX_DF_RISC,				MX_DE_BI_BIG,		32,		1,	1,	4,	32,		32,		1 },
			{ MX_DA_Z8000,			ui32Var | ui32Flags | ui32Borrow | ui32Priv | ui32Seg,										MX_DF_CISC,				MX_DE_BIG,			16,		1,	0,	2,	23,		16,		0 },
			{ MX_DA_NS32000,		ui32Var | ui32Flags | ui32Priv | ui32Fpu,													MX_DF_CISC,				MX_DE_LITTLE,		8,		1,	0,	1,	24,		32,		0 },
			{ MX_DA_PDP8,			ui32Acc | ui32Units | ui32WordAddr,															MX_DF_CISC,				MX_DE_NONE,			12,		1,	1,	1,	12,		12,		0 },
			{ MX_DA_PDP11,			ui32Var | ui32Flags | ui32Borrow | ui32PcReg | ui32Priv,									MX_DF_CISC,				MX_DE_LITTLE,		16,		1,	3,	2,	16,		16,		0 },
			{ MX_DA_VAX,			ui32Var | ui32Flags | ui32Borrow | ui32PcReg | ui32Priv | ui32Fpu,							MX_DF_CISC,				MX_DE_LITTLE,		8,		1,	0,	1,	32,		32,		0 },
			{ MX_DA_S390,			ui32Var | ui32Flags | ui32Priv | ui32Fpu | ui32Simd,										MX_DF_CISC,				MX_DE_BIG,			16,		1,	3,	2,	64,		64,		0 },

			{ MX_DA_AVR,			ui32Var | ui32Flags | ui32Borrow | ui32Harvard | ui32WordAddr | ui32LoadStore,				MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		16,		1,	2,	2,	22,		8,		0 },
			{ MX_DA_PIC12,			ui32Flags | ui32Acc | ui32Harvard | ui32WordAddr | ui32Units,								MX_DF_MICROCONTROLLER,	MX_DE_NONE,			12,		1,	1,	1,	11,		8,		0 },
			{ MX_DA_PIC14,			ui32Flags | ui32Acc | ui32Harvard | ui32WordAddr | ui32Units,								MX_DF_MICROCONTROLLER,	MX_DE_NONE,			14,		1,	1,	1,	13,		8,		0 },
			{ MX_DA_PIC16,			ui32Var | ui32Flags | ui32Acc | ui32Harvard,												MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		16,		1,	2,	2,	21,		8,		0 },
			{ MX_DA_PIC24,			ui32Var | ui32Flags | ui32Harvard | ui32WordAddr | ui32Units,								MX_DF_MICROCONTROLLER,	MX_DE_NONE,			24,		1,	2,	1,	23,		16,		0 },
			{ MX_DA_MSP430,			ui32Var | ui32Flags | ui32PcReg,															MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		16,		1,	3,	2,	16,		16,		0 },
			{ MX_DA_MSP430X,		ui32Var | ui32Flags | ui32PcReg,															MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		16,		1,	4,	2,	20,		20,		0 },
			{ MX_DA_STM8,			ui32Var | ui32Flags | ui32Borrow | ui32Acc,													MX_DF_MICROCONTROLLER,	MX_DE_BIG,			8,		1,	5,	1,	24,		8,		0 },
			{ MX_DA_RX,				ui32Var | ui32Flags | ui32Priv | ui32Fpu,													MX_DF_MICROCONTROLLER,	MX_DE_LITTLE,		8,		1,	8,	1,	32,		32,		0 },
			{ MX_DA_BLACKFIN,		ui32Var | ui32Packets | ui32Flags | ui32LoadStore,											MX_DF_DSP,				MX_DE_LITTLE,		16,		1,	4,	2,	32,		32,		0 },
			{ MX_DA_TMS320C6X,		ui32Var | ui32Packets | ui32Pred | ui32Delay | ui32LoadStore,								MX_DF_DSP,				MX_DE_BI_LITTLE,	16,		1,	2,	2,	32,		32,		5 },
			{ MX_DA_DSP56K,			ui32Var | ui32Packets | ui32Flags | ui32Harvard | ui32WordAddr | ui32Units,					MX_DF_DSP,				MX_DE_NONE,			24,		1,	2,	1,	16,		24,		0 },

			{ MX_DA_JVM,			ui32Var | ui32Virtual | ui32Stack,															MX_DF_VIRTUAL,			MX_DE_BIG,			8,		1,	0,	1,	0,		32,		0 },
			{ MX_DA_CIL,			ui32Var | ui32Virtual | ui32Stack,															MX_DF_VIRTUAL,			MX_DE_LITTLE,		8,		1,	0,	1,	0,		64,		0 },
			{ MX_DA_DALVIK,			ui32Var | ui32Virtual | ui32WordAddr,														MX_DF_VIRTUAL,			MX_DE_LITTLE,		16,		1,	5,	2,	32,		32,		0 },
			{ MX_DA_WASM,			ui32Var | ui32Virtual | ui32Stack,															MX_DF_VIRTUAL,			MX_DE_LITTLE,		8,		1,	0,	1,	32,		64,		0 },
			{ MX_DA_EBPF,			ui32Var | ui32LoadStore,																	MX_DF_VIRTUAL,			MX_DE_LITTLE,		64,		1,	2,	8,	64,		64,		0 },
			{ MX_DA_SPIRV,			ui32Var | ui32Virtual,																		MX_DF_VIRTUAL,			MX_DE_LITTLE,		32,		1,	0,	4,	0,		0,		0 },
			{ MX_DA_DXBC,			ui32Var | ui32Virtual,																		MX_DF_VIRTUAL,			MX_DE_LITTLE,		32,		1,	0,	4,	0,		32,		0 },
			{ MX_DA_NV_SASS,		ui32Var | ui32Pred | ui32LoadStore | ui32Simd,												MX_DF_GPU,				MX_DE_LITTLE,		64,		1,	2,	8,	64,		32,		0 },
			{ MX_DA_AMD_GCN,		ui32Var | ui32LoadStore | ui32Simd,															MX_DF_GPU,				MX_DE_LITTLE,		32,		1,	3,	4,	64,		32,		0 },
			{ MX_DA_PICA200,		ui32Harvard | ui32Fpu | ui32Simd,															MX_DF_GPU,				MX_DE_LITTLE,		32,		1,	1,	4,	14,		96,		0 },
		};

		/** Returned for unknown instruction sets. */
		const MX_DIS_ISA_INFO										g_diiUnknown = {};

	}	// namespace

	// == Functions.
	/**
	 * Gets the properties of an instruction set.
	 *
	 * \param _ui32Architecture The instruction set (MX_DIS_ARCHITECTURE).
	 * \return Returns the properties, or properties with MX_DA_UNKNOWN as the architecture if the instruction set is not known.
	 **/
	const MX_DIS_ISA_INFO & CDisasmIsa::Info( uint32_t _ui32Architecture ) {
		for ( const auto & diiThis : g_diiIsas ) {
			if ( diiThis.ui32Architecture == _ui32Architecture ) { return diiThis; }
		}
		return g_diiUnknown;
	}

	/**
	 * Gets the number of known instruction sets.
	 *
	 * \return Returns the number of entries At() accepts.
	 **/
	size_t CDisasmIsa::Total() {
		return std::size( g_diiIsas );
	}

	/**
	 * Gets the properties of an instruction set by index.
	 *
	 * \param _sIdx The index, below Total().
	 * \return Returns the properties, or properties with MX_DA_UNKNOWN as the architecture if _sIdx is out of range.
	 **/
	const MX_DIS_ISA_INFO & CDisasmIsa::At( size_t _sIdx ) {
		if ( _sIdx >= std::size( g_diiIsas ) ) { return g_diiUnknown; }
		return g_diiIsas[_sIdx];
	}

	/**
	 * Gets the most bytes an instruction of an instruction set can have.
	 *
	 * \param _diiInfo The properties of the instruction set.
	 * \return Returns the most bytes, at most MX_DL_MAX_BYTES (MX_DL_MAX_BYTES if not bounded).
	 **/
	size_t CDisasmIsa::MaxBytes( const MX_DIS_ISA_INFO &_diiInfo ) {
		if ( !_diiInfo.ui8MaxUnits ) { return MX_DL_MAX_BYTES; }
		return std::min<size_t>( UnitsToBytes( _diiInfo, _diiInfo.ui8MaxUnits ), MX_DL_MAX_BYTES );
	}

	/**
	 * Gets the fewest bytes an instruction of an instruction set can have.
	 *
	 * \param _diiInfo The properties of the instruction set.
	 * \return Returns the fewest bytes (at least 1).
	 **/
	size_t CDisasmIsa::MinBytes( const MX_DIS_ISA_INFO &_diiInfo ) {
		return std::max<size_t>( UnitsToBytes( _diiInfo, std::max<uint32_t>( _diiInfo.ui8MinUnits, 1 ) ), 1 );
	}

	/**
	 * Gets the number of bytes that store a number of instruction units (units that are not a multiple of 8 bits are stored in the
	 *	fewest whole bytes that hold them, as emulators store them).
	 *
	 * \param _diiInfo The properties of the instruction set.
	 * \param _ui32Units The number of units.
	 * \return Returns the number of bytes.
	 **/
	size_t CDisasmIsa::UnitsToBytes( const MX_DIS_ISA_INFO &_diiInfo, uint32_t _ui32Units ) {
		const size_t sUnitBytes = (size_t( std::max<uint8_t>( _diiInfo.ui8UnitBits, 1 ) ) + 7) / 8;
		return sUnitBytes * _ui32Units;
	}

}	// namespace mx
