#include "MXDisasm6502.h"

#include <algorithm>
#include <cstring>


namespace mx {

	namespace {

		constexpr uint8_t											ui8RA = uint8_t( 1U << CDisasm6502::MX_R_A );
		constexpr uint8_t											ui8RX = uint8_t( 1U << CDisasm6502::MX_R_X );
		constexpr uint8_t											ui8RY = uint8_t( 1U << CDisasm6502::MX_R_Y );
		constexpr uint8_t											ui8RS = uint8_t( 1U << CDisasm6502::MX_R_S );
		constexpr uint8_t											ui8RP = uint8_t( 1U << CDisasm6502::MX_R_P );
		constexpr uint8_t											ui8RPc = uint8_t( 1U << CDisasm6502::MX_R_PC );
		constexpr uint8_t											ui8NZ = CDisasm6502::MX_P_N | CDisasm6502::MX_P_Z;
		constexpr uint8_t											ui8NZC = CDisasm6502::MX_P_N | CDisasm6502::MX_P_Z | CDisasm6502::MX_P_C;
		constexpr uint8_t											ui8NVZC = CDisasm6502::MX_P_N | CDisasm6502::MX_P_V | CDisasm6502::MX_P_Z | CDisasm6502::MX_P_C;
		constexpr uint8_t											ui8CD = CDisasm6502::MX_P_C | CDisasm6502::MX_P_D;

	}	// namespace

	// == Members.
	/** The opcodes. */
	const CDisasm6502::MX_OPCODE CDisasm6502::m_oOpcodes[256] = {
		{ MX_M_BRK, MX_A_IMP, 7, 0 },
		{ MX_M_ORA, MX_A_IZX, 6, 0 },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SLO, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZP, 3, MX_OF_UNDOCUMENTED },
		{ MX_M_ORA, MX_A_ZP, 3, 0 },
		{ MX_M_ASL, MX_A_ZP, 5, 0 },
		{ MX_M_SLO, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_PHP, MX_A_IMP, 3, 0 },
		{ MX_M_ORA, MX_A_IMM, 2, 0 },
		{ MX_M_ASL, MX_A_ACC, 2, 0 },
		{ MX_M_ANC, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABS, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_ORA, MX_A_ABS, 4, 0 },
		{ MX_M_ASL, MX_A_ABS, 6, 0 },
		{ MX_M_SLO, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BPL, MX_A_REL, 2, 0 },
		{ MX_M_ORA, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SLO, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_ORA, MX_A_ZPX, 4, 0 },
		{ MX_M_ASL, MX_A_ZPX, 6, 0 },
		{ MX_M_SLO, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_CLC, MX_A_IMP, 2, 0 },
		{ MX_M_ORA, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SLO, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_ORA, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_ASL, MX_A_ABX, 7, 0 },
		{ MX_M_SLO, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_JSR, MX_A_ABS, 6, 0 },
		{ MX_M_AND, MX_A_IZX, 6, 0 },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RLA, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_BIT, MX_A_ZP, 3, 0 },
		{ MX_M_AND, MX_A_ZP, 3, 0 },
		{ MX_M_ROL, MX_A_ZP, 5, 0 },
		{ MX_M_RLA, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_PLP, MX_A_IMP, 4, 0 },
		{ MX_M_AND, MX_A_IMM, 2, 0 },
		{ MX_M_ROL, MX_A_ACC, 2, 0 },
		{ MX_M_ANC, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_BIT, MX_A_ABS, 4, 0 },
		{ MX_M_AND, MX_A_ABS, 4, 0 },
		{ MX_M_ROL, MX_A_ABS, 6, 0 },
		{ MX_M_RLA, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BMI, MX_A_REL, 2, 0 },
		{ MX_M_AND, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RLA, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_AND, MX_A_ZPX, 4, 0 },
		{ MX_M_ROL, MX_A_ZPX, 6, 0 },
		{ MX_M_RLA, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_SEC, MX_A_IMP, 2, 0 },
		{ MX_M_AND, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RLA, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_AND, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_ROL, MX_A_ABX, 7, 0 },
		{ MX_M_RLA, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_RTI, MX_A_IMP, 6, 0 },
		{ MX_M_EOR, MX_A_IZX, 6, 0 },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SRE, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZP, 3, MX_OF_UNDOCUMENTED },
		{ MX_M_EOR, MX_A_ZP, 3, 0 },
		{ MX_M_LSR, MX_A_ZP, 5, 0 },
		{ MX_M_SRE, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_PHA, MX_A_IMP, 3, 0 },
		{ MX_M_EOR, MX_A_IMM, 2, 0 },
		{ MX_M_LSR, MX_A_ACC, 2, 0 },
		{ MX_M_ALR, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_JMP, MX_A_ABS, 3, 0 },
		{ MX_M_EOR, MX_A_ABS, 4, 0 },
		{ MX_M_LSR, MX_A_ABS, 6, 0 },
		{ MX_M_SRE, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BVC, MX_A_REL, 2, 0 },
		{ MX_M_EOR, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SRE, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_EOR, MX_A_ZPX, 4, 0 },
		{ MX_M_LSR, MX_A_ZPX, 6, 0 },
		{ MX_M_SRE, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_CLI, MX_A_IMP, 2, 0 },
		{ MX_M_EOR, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SRE, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_EOR, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_LSR, MX_A_ABX, 7, 0 },
		{ MX_M_SRE, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_RTS, MX_A_IMP, 6, 0 },
		{ MX_M_ADC, MX_A_IZX, 6, 0 },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RRA, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZP, 3, MX_OF_UNDOCUMENTED },
		{ MX_M_ADC, MX_A_ZP, 3, 0 },
		{ MX_M_ROR, MX_A_ZP, 5, 0 },
		{ MX_M_RRA, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_PLA, MX_A_IMP, 4, 0 },
		{ MX_M_ADC, MX_A_IMM, 2, 0 },
		{ MX_M_ROR, MX_A_ACC, 2, 0 },
		{ MX_M_ARR, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_JMP, MX_A_IND, 5, 0 },
		{ MX_M_ADC, MX_A_ABS, 4, 0 },
		{ MX_M_ROR, MX_A_ABS, 6, 0 },
		{ MX_M_RRA, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BVS, MX_A_REL, 2, 0 },
		{ MX_M_ADC, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RRA, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_ADC, MX_A_ZPX, 4, 0 },
		{ MX_M_ROR, MX_A_ZPX, 6, 0 },
		{ MX_M_RRA, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_SEI, MX_A_IMP, 2, 0 },
		{ MX_M_ADC, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_RRA, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_ADC, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_ROR, MX_A_ABX, 7, 0 },
		{ MX_M_RRA, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_STA, MX_A_IZX, 6, 0 },
		{ MX_M_NOP, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SAX, MX_A_IZX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_STY, MX_A_ZP, 3, 0 },
		{ MX_M_STA, MX_A_ZP, 3, 0 },
		{ MX_M_STX, MX_A_ZP, 3, 0 },
		{ MX_M_SAX, MX_A_ZP, 3, MX_OF_UNDOCUMENTED },
		{ MX_M_DEY, MX_A_IMP, 2, 0 },
		{ MX_M_NOP, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_TXA, MX_A_IMP, 2, 0 },
		{ MX_M_XAA, MX_A_IMM, 2, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_STY, MX_A_ABS, 4, 0 },
		{ MX_M_STA, MX_A_ABS, 4, 0 },
		{ MX_M_STX, MX_A_ABS, 4, 0 },
		{ MX_M_SAX, MX_A_ABS, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_BCC, MX_A_REL, 2, 0 },
		{ MX_M_STA, MX_A_IZY, 6, 0 },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_SHA, MX_A_IZY, 6, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_STY, MX_A_ZPX, 4, 0 },
		{ MX_M_STA, MX_A_ZPX, 4, 0 },
		{ MX_M_STX, MX_A_ZPY, 4, 0 },
		{ MX_M_SAX, MX_A_ZPY, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_TYA, MX_A_IMP, 2, 0 },
		{ MX_M_STA, MX_A_ABY, 5, 0 },
		{ MX_M_TXS, MX_A_IMP, 2, 0 },
		{ MX_M_TAS, MX_A_ABY, 5, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_SHY, MX_A_ABX, 5, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_STA, MX_A_ABX, 5, 0 },
		{ MX_M_SHX, MX_A_ABY, 5, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_SHA, MX_A_ABY, 5, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_LDY, MX_A_IMM, 2, 0 },
		{ MX_M_LDA, MX_A_IZX, 6, 0 },
		{ MX_M_LDX, MX_A_IMM, 2, 0 },
		{ MX_M_LAX, MX_A_IZX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_LDY, MX_A_ZP, 3, 0 },
		{ MX_M_LDA, MX_A_ZP, 3, 0 },
		{ MX_M_LDX, MX_A_ZP, 3, 0 },
		{ MX_M_LAX, MX_A_ZP, 3, MX_OF_UNDOCUMENTED },
		{ MX_M_TAY, MX_A_IMP, 2, 0 },
		{ MX_M_LDA, MX_A_IMM, 2, 0 },
		{ MX_M_TAX, MX_A_IMP, 2, 0 },
		{ MX_M_LAX, MX_A_IMM, 2, MX_OF_UNDOCUMENTED | MX_OF_UNSTABLE },
		{ MX_M_LDY, MX_A_ABS, 4, 0 },
		{ MX_M_LDA, MX_A_ABS, 4, 0 },
		{ MX_M_LDX, MX_A_ABS, 4, 0 },
		{ MX_M_LAX, MX_A_ABS, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_BCS, MX_A_REL, 2, 0 },
		{ MX_M_LDA, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_LAX, MX_A_IZY, 5, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_LDY, MX_A_ZPX, 4, 0 },
		{ MX_M_LDA, MX_A_ZPX, 4, 0 },
		{ MX_M_LDX, MX_A_ZPY, 4, 0 },
		{ MX_M_LAX, MX_A_ZPY, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_CLV, MX_A_IMP, 2, 0 },
		{ MX_M_LDA, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_TSX, MX_A_IMP, 2, 0 },
		{ MX_M_LAS, MX_A_ABY, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_LDY, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_LDA, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_LDX, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_LAX, MX_A_ABY, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_CPY, MX_A_IMM, 2, 0 },
		{ MX_M_CMP, MX_A_IZX, 6, 0 },
		{ MX_M_NOP, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_DCP, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_CPY, MX_A_ZP, 3, 0 },
		{ MX_M_CMP, MX_A_ZP, 3, 0 },
		{ MX_M_DEC, MX_A_ZP, 5, 0 },
		{ MX_M_DCP, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_INY, MX_A_IMP, 2, 0 },
		{ MX_M_CMP, MX_A_IMM, 2, 0 },
		{ MX_M_DEX, MX_A_IMP, 2, 0 },
		{ MX_M_AXS, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_CPY, MX_A_ABS, 4, 0 },
		{ MX_M_CMP, MX_A_ABS, 4, 0 },
		{ MX_M_DEC, MX_A_ABS, 6, 0 },
		{ MX_M_DCP, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BNE, MX_A_REL, 2, 0 },
		{ MX_M_CMP, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_DCP, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_CMP, MX_A_ZPX, 4, 0 },
		{ MX_M_DEC, MX_A_ZPX, 6, 0 },
		{ MX_M_DCP, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_CLD, MX_A_IMP, 2, 0 },
		{ MX_M_CMP, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_DCP, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_CMP, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_DEC, MX_A_ABX, 7, 0 },
		{ MX_M_DCP, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_CPX, MX_A_IMM, 2, 0 },
		{ MX_M_SBC, MX_A_IZX, 6, 0 },
		{ MX_M_NOP, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_ISC, MX_A_IZX, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_CPX, MX_A_ZP, 3, 0 },
		{ MX_M_SBC, MX_A_ZP, 3, 0 },
		{ MX_M_INC, MX_A_ZP, 5, 0 },
		{ MX_M_ISC, MX_A_ZP, 5, MX_OF_UNDOCUMENTED },
		{ MX_M_INX, MX_A_IMP, 2, 0 },
		{ MX_M_SBC, MX_A_IMM, 2, 0 },
		{ MX_M_NOP, MX_A_IMP, 2, 0 },
		{ MX_M_SBC, MX_A_IMM, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_CPX, MX_A_ABS, 4, 0 },
		{ MX_M_SBC, MX_A_ABS, 4, 0 },
		{ MX_M_INC, MX_A_ABS, 6, 0 },
		{ MX_M_ISC, MX_A_ABS, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_BEQ, MX_A_REL, 2, 0 },
		{ MX_M_SBC, MX_A_IZY, 5, MX_OF_PAGE },
		{ MX_M_JAM, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_ISC, MX_A_IZY, 8, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ZPX, 4, MX_OF_UNDOCUMENTED },
		{ MX_M_SBC, MX_A_ZPX, 4, 0 },
		{ MX_M_INC, MX_A_ZPX, 6, 0 },
		{ MX_M_ISC, MX_A_ZPX, 6, MX_OF_UNDOCUMENTED },
		{ MX_M_SED, MX_A_IMP, 2, 0 },
		{ MX_M_SBC, MX_A_ABY, 4, MX_OF_PAGE },
		{ MX_M_NOP, MX_A_IMP, 2, MX_OF_UNDOCUMENTED },
		{ MX_M_ISC, MX_A_ABY, 7, MX_OF_UNDOCUMENTED },
		{ MX_M_NOP, MX_A_ABX, 4, MX_OF_PAGE | MX_OF_UNDOCUMENTED },
		{ MX_M_SBC, MX_A_ABX, 4, MX_OF_PAGE },
		{ MX_M_INC, MX_A_ABX, 7, 0 },
		{ MX_M_ISC, MX_A_ABX, 7, MX_OF_UNDOCUMENTED },
	};

	/** What each mnemonic does. */
	const CDisasm6502::MX_SEMANTICS CDisasm6502::m_sSemantics[MX_M_TOTAL] = {
		{ MX_DG_ARITHMETIC,							ui8CD,		ui8NVZC,	0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC,								0,			ui8NZ,		0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_SHIFT,								0,			ui8NZC,		0,			0,			0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_C,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_CC,		0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_C,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_CS,		0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_Z,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_EQ,		0 },
		{ MX_DG_COMPARE | MX_DG_BIT,				0,			MX_P_N | MX_P_V | MX_P_Z,	0,	0,		ui8RA,					0,						MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_N,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_MI,		0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_Z,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_NE,		0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_N,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_PL,		0 },
		{ MX_DG_INTERRUPT | MX_DG_DEBUG | MX_DG_STACK,	MX_P_ALL,	MX_P_I,	MX_P_I,		0,			ui8RS | ui8RP | ui8RPc,	ui8RS | ui8RPc,			MX_MA_NONE,		MX_DFL_INTERRUPT,			MX_DC_ALWAYS,	-3 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_V,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_VC,		0 },
		{ MX_DG_BRANCH | MX_DG_CONDITIONAL,			MX_P_V,		0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_JUMP_COND,			MX_DC_VS,		0 },
		{ MX_DG_FLAGS,								0,			MX_P_C,		0,			MX_P_C,		0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS | MX_DG_DECIMAL,				0,			MX_P_D,		0,			MX_P_D,		0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS | MX_DG_SYSTEM,				0,			MX_P_I,		0,			MX_P_I,		0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS,								0,			MX_P_V,		0,			MX_P_V,		0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_COMPARE,							0,			ui8NZC,		0,			0,			ui8RA,					0,						MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_COMPARE,							0,			ui8NZC,		0,			0,			ui8RX,					0,						MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_COMPARE,							0,			ui8NZC,		0,			0,			ui8RY,					0,						MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			ui8RX,					ui8RX,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			ui8RY,					ui8RY,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC,								0,			ui8NZ,		0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			ui8RX,					ui8RX,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							0,			ui8NZ,		0,			0,			ui8RY,					ui8RY,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_BRANCH,								0,			0,			0,			0,			0,						ui8RPc,					MX_MA_NONE,		MX_DFL_JUMP,				MX_DC_ALWAYS,	0 },
		{ MX_DG_BRANCH | MX_DG_STACK,				0,			0,			0,			0,			ui8RS | ui8RPc,			ui8RS | ui8RPc,			MX_MA_NONE,		MX_DFL_CALL,				MX_DC_ALWAYS,	-2 },
		{ MX_DG_LOAD,								0,			ui8NZ,		0,			0,			0,						ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOAD,								0,			ui8NZ,		0,			0,			0,						ui8RX,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOAD,								0,			ui8NZ,		0,			0,			0,						ui8RY,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_SHIFT,								0,			ui8NZC,		0,			MX_P_N,		0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_NOP,								0,			0,			0,			0,			0,						0,						MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC,								0,			ui8NZ,		0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STACK | MX_DG_STORE,				0,			0,			0,			0,			ui8RA | ui8RS,			ui8RS,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	-1 },
		{ MX_DG_STACK | MX_DG_STORE | MX_DG_FLAGS,	MX_P_ALL,	0,			0,			0,			ui8RP | ui8RS,			ui8RS,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	-1 },
		{ MX_DG_STACK | MX_DG_LOAD,					0,			ui8NZ,		0,			0,			ui8RS,					ui8RA | ui8RS,			MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	1 },
		{ MX_DG_STACK | MX_DG_LOAD | MX_DG_FLAGS,	0,			MX_P_ALL,	0,			0,			ui8RS,					ui8RP | ui8RS,			MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	1 },
		{ MX_DG_ROTATE,								MX_P_C,		ui8NZC,		0,			0,			0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ROTATE,								MX_P_C,		ui8NZC,		0,			0,			0,						0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_BRANCH | MX_DG_INTERRUPT | MX_DG_STACK,	0,		MX_P_ALL,	0,			0,			ui8RS,					ui8RS | ui8RP | ui8RPc,	MX_MA_NONE,		MX_DFL_RETURN_INTERRUPT,	MX_DC_ALWAYS,	3 },
		{ MX_DG_BRANCH | MX_DG_STACK,				0,			0,			0,			0,			ui8RS,					ui8RS | ui8RPc,			MX_MA_NONE,		MX_DFL_RETURN,				MX_DC_ALWAYS,	2 },
		{ MX_DG_ARITHMETIC,							ui8CD,		ui8NVZC,	0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS,								0,			MX_P_C,		MX_P_C,		0,			0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS | MX_DG_DECIMAL,				0,			MX_P_D,		MX_P_D,		0,			0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_FLAGS | MX_DG_SYSTEM,				0,			MX_P_I,		MX_P_I,		0,			0,						0,						MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RA,					0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RX,					0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RY,					0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE,								0,			ui8NZ,		0,			0,			ui8RA,					ui8RX,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE,								0,			ui8NZ,		0,			0,			ui8RA,					ui8RY,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE,								0,			ui8NZ,		0,			0,			ui8RS,					ui8RX,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE,								0,			ui8NZ,		0,			0,			ui8RX,					ui8RA,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE | MX_DG_STACK,					0,			0,			0,			0,			ui8RX,					ui8RS,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_MOVE,								0,			ui8NZ,		0,			0,			ui8RY,					ui8RA,					MX_MA_NONE,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC | MX_DG_SHIFT,				0,			ui8NZC,		0,			MX_P_N,		ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC,								0,			ui8NZC,		0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC | MX_DG_ROTATE,				ui8CD,		ui8NVZC,	0,			0,			ui8RA,					ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC | MX_DG_LOGIC,			0,			ui8NZC,		0,			0,			ui8RA | ui8RX,			ui8RX,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC | MX_DG_COMPARE,			0,			ui8NZC,		0,			0,			ui8RA,					0,						MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ARITHMETIC,							ui8CD,		ui8NVZC,	0,			0,			ui8RA,					ui8RA,					MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_POWER,								0,			0,			0,			0,			0,						0,						MX_MA_NONE,		MX_DFL_HALT,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOAD | MX_DG_LOGIC | MX_DG_STACK,	0,			ui8NZ,		0,			0,			ui8RS,					ui8RA | ui8RX | ui8RS,	MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOAD,								0,			ui8NZ,		0,			0,			0,						ui8RA | ui8RX,			MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ROTATE | MX_DG_LOGIC,				MX_P_C,		ui8NZC,		0,			0,			ui8RA,					ui8RA,					MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_ROTATE | MX_DG_ARITHMETIC,			ui8CD,		ui8NVZC,	0,			0,			ui8RA,					ui8RA,					MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RA | ui8RX,			0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RA | ui8RX,			0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RX,					0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE,								0,			0,			0,			0,			ui8RY,					0,						MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_SHIFT | MX_DG_LOGIC,				0,			ui8NZC,		0,			0,			ui8RA,					ui8RA,					MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_SHIFT | MX_DG_LOGIC,				0,			ui8NZC,		0,			0,			ui8RA,					ui8RA,					MX_MA_RMW,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_STORE | MX_DG_STACK,				0,			0,			0,			0,			ui8RA | ui8RX,			ui8RS,					MX_MA_WRITE,	MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
		{ MX_DG_LOGIC,								0,			ui8NZ,		0,			0,			ui8RA | ui8RX,			ui8RA,					MX_MA_READ,		MX_DFL_NONE,				MX_DC_ALWAYS,	0 },
	};

	CDisasm6502::CDisasm6502( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture == MX_DA_6502 ? uint32_t( MX_DA_6502 ) : uint32_t( MX_DA_2A03 ) ) {
	}
	CDisasm6502::~CDisasm6502() {
	}

	// == Functions.
	/**
	 * Decodes one instruction.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext Where and how to decode.
	 * \param _ui8Level How much to work out (MX_DIS_DECODE_LEVEL).
	 * \param _diInstruction Receives the instruction.
	 * \return Returns true if the instruction was decoded without errors.
	 **/
	bool CDisasm6502::Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		Reset( _diInstruction, _dcContext, m_ui32Architecture );
		_diInstruction.ui8Level = _ui8Level;
		if ( !_pui8Bytes || !_sSize ) {
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		const MX_OPCODE & oOp = m_oOpcodes[_pui8Bytes[0]];
		const MX_SEMANTICS & sSem = m_sSemantics[oOp.ui8Mnemonic];
		const uint8_t ui8Len = ModeSize( oOp.ui8Mode );
		_diInstruction.ui32Opcode = _pui8Bytes[0];
		_diInstruction.ui32Mnemonic = oOp.ui8Mnemonic;
		_diInstruction.ui32Form = oOp.ui8Mode;
		_diInstruction.ui8OpcodeOffset = 0;
		_diInstruction.ui8OpcodeBytes = 1;
		if ( _sSize < ui8Len ) {
			_diInstruction.ui8Size = uint8_t( _sSize );
			_diInstruction.ui8Units = uint8_t( _sSize );
			std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, _sSize );
			_diInstruction.ui64NextAddress = _dcContext.ui64Address + _sSize;
			_diInstruction.ui32Errors = MX_DER_TRUNCATED;
			return false;
		}
		_diInstruction.ui8Size = ui8Len;
		_diInstruction.ui8Units = ui8Len;
		std::memcpy( _diInstruction.ui8Bytes, _pui8Bytes, ui8Len );
		_diInstruction.ui64NextAddress = _dcContext.ui64Address + ui8Len;

		const bool bUndoc = (oOp.ui8Flags & MX_OF_UNDOCUMENTED) != 0;
		const bool bUnstable = (oOp.ui8Flags & MX_OF_UNSTABLE) != 0;
		if ( (bUndoc && !(m_ddoOptions.ui32Accept & MX_DAC_UNDOCUMENTED)) || (bUnstable && !(m_ddoOptions.ui32Accept & MX_DAC_UNSTABLE)) ) {
			_diInstruction.ui32Errors |= MX_DER_NOT_ACCEPTED;
		}
		if ( _ui8Level == MX_DDL_LENGTH ) { return _diInstruction.ui32Errors == MX_DER_NONE; }

		const bool b16 = _dcContext.ui64Address <= 0xFFFF;
		const uint64_t ui64Imm8 = (ui8Len >= 2) ? _pui8Bytes[1] : 0;
		const uint64_t ui64Abs = (ui8Len >= 3) ? (uint64_t( _pui8Bytes[1] ) | (uint64_t( _pui8Bytes[2] ) << 8)) : 0;
		const uint8_t ui8Mem = (oOp.ui8Mode == MX_A_ACC || oOp.ui8Mode == MX_A_IMP || oOp.ui8Mode == MX_A_IMM || oOp.ui8Mode == MX_A_REL) ? uint8_t( MX_MA_NONE ) : sSem.ui8Memory;
		const bool bJump = oOp.ui8Mnemonic == MX_M_JMP || oOp.ui8Mnemonic == MX_M_JSR;

		_diInstruction.ui64Groups = sSem.ui64Groups;
		if ( bUndoc ) {
			_diInstruction.ui64Groups |= MX_DG_UNDOCUMENTED;
			_diInstruction.ui64Warnings |= MX_DW_UNDOCUMENTED;
		}
		if ( bUnstable ) {
			_diInstruction.ui64Groups |= MX_DG_UNSTABLE;
			_diInstruction.ui64Warnings |= MX_DW_UNSTABLE;
		}
		if ( ui8Mem == MX_MA_READ ) { _diInstruction.ui64Groups |= MX_DG_LOAD; }
		else if ( ui8Mem == MX_MA_WRITE ) { _diInstruction.ui64Groups |= MX_DG_STORE; }
		else if ( ui8Mem == MX_MA_RMW ) { _diInstruction.ui64Groups |= MX_DG_LOAD | MX_DG_STORE; }
		_diInstruction.ui8Flow = sSem.ui8Flow;
		_diInstruction.ui8Condition = sSem.ui8Condition;
		_diInstruction.ui8RawCondition = (sSem.ui8Flow == MX_DFL_JUMP_COND) ? uint8_t( _pui8Bytes[0] >> 5 ) : 0;

		MX_DIS_OPERAND doOp;
		doOp.ui8EncodedOffset = 1;
		doOp.ui8EncodedBytes = uint8_t( ui8Len - 1 );
		switch ( oOp.ui8Mode ) {
			case MX_A_ACC : {
				doOp.ui8Kind = MX_DOK_REGISTER;
				doOp.rRegister = Register( MX_R_A );
				doOp.ui32Flags = MX_DOF_ACCUMULATOR | MX_DOF_DESTINATION;
				doOp.ui8Access = MX_DAS_READ_WRITE;
				doOp.ui32SizeBits = 8;
				doOp.ui8DataKind = MX_DDK_UINT;
				doOp.ui8EncodedOffset = 0;
				doOp.ui8EncodedBytes = 0;
				AddOperand( _diInstruction, doOp );
				break;
			}
			case MX_A_IMM : {
				doOp.ui8Kind = MX_DOK_IMMEDIATE;
				doOp.ui64Value = ui64Imm8;
				doOp.ui8ValueBytes = 1;
				doOp.ui32SizeBits = 8;
				doOp.ui8Access = MX_DAS_READ;
				doOp.ui8DataKind = MX_DDK_UINT;
				if ( !ui64Imm8 ) { doOp.ui32Flags |= MX_DOF_ZERO; }
				AddOperand( _diInstruction, doOp );
				break;
			}
			case MX_A_REL : {
				const int64_t i64Rel = SignExtend( ui64Imm8, 8 );
				uint64_t ui64Target = uint64_t( int64_t( _diInstruction.ui64NextAddress ) + i64Rel );
				if ( b16 ) { ui64Target &= 0xFFFF; }
				doOp.ui8Kind = MX_DOK_ADDRESS;
				doOp.ui64Value = ui64Target;
				doOp.ui8ValueBytes = 1;
				doOp.ui32SizeBits = 16;
				doOp.ui32Flags = MX_DOF_JUMP_TARGET | MX_DOF_SIGNED;
				doOp.ui8DataKind = MX_DDK_CODE_POINTER;
				AddOperand( _diInstruction, doOp );
				AddTarget( _diInstruction, ui64Target );
				_diInstruction.ui32FlowFlags |= MX_DFF_RELATIVE | MX_DFF_SHORT | MX_DFF_FALLS_THROUGH;
				if ( ui64Target == _dcContext.ui64Address ) { _diInstruction.ui64Warnings |= MX_DW_SELF_BRANCH; }
				break;
			}
			case MX_A_IMP : { break; }
			default : {
				if ( bJump && oOp.ui8Mode == MX_A_ABS ) {
					doOp.ui8Kind = MX_DOK_ADDRESS;
					doOp.ui64Value = ui64Abs;
					doOp.ui8ValueBytes = 2;
					doOp.ui32SizeBits = 16;
					doOp.ui32Flags = (oOp.ui8Mnemonic == MX_M_JSR) ? MX_DOF_CALL_TARGET : MX_DOF_JUMP_TARGET;
					doOp.ui8DataKind = MX_DDK_CODE_POINTER;
					AddOperand( _diInstruction, doOp );
					AddTarget( _diInstruction, ui64Abs );
					_diInstruction.ui32FlowFlags |= MX_DFF_ABSOLUTE;
					if ( oOp.ui8Mnemonic == MX_M_JSR ) { _diInstruction.ui32FlowFlags |= MX_DFF_FALLS_THROUGH; }
					else if ( ui64Abs == _dcContext.ui64Address ) { _diInstruction.ui64Warnings |= MX_DW_SELF_BRANCH; }
					break;
				}
				doOp.ui8Kind = MX_DOK_MEMORY;
				doOp.ui32SizeBits = 8;
				doOp.ui8DataKind = MX_DDK_UINT;
				doOp.ui8Access = (ui8Mem == MX_MA_READ) ? MX_DAS_READ : (ui8Mem == MX_MA_WRITE) ? MX_DAS_WRITE : (ui8Mem == MX_MA_RMW) ? MX_DAS_READ_WRITE : MX_DAS_NONE;
				MX_DIS_MEMORY & dmMem = doOp.mMemory;
				dmMem.ui16AddressBits = 16;
				switch ( oOp.ui8Mode ) {
					case MX_A_ZP : {
						dmMem.ui32Flags = MX_DMF_ABSOLUTE | MX_DMF_DIRECT_PAGE | MX_DMF_ADDRESS_KNOWN;
						dmMem.i64Displacement = int64_t( ui64Imm8 );
						dmMem.ui64Address = ui64Imm8;
						dmMem.ui8DisplacementBytes = 1;
						doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
						break;
					}
					case MX_A_ZPX : {}
					case MX_A_ZPY : {
						dmMem.ui32Flags = MX_DMF_DISPLACEMENT | MX_DMF_INDEX | MX_DMF_DIRECT_PAGE | MX_DMF_WRAPS_PAGE;
						dmMem.rIndex = Register( (oOp.ui8Mode == MX_A_ZPX) ? MX_R_X : MX_R_Y );
						dmMem.ui8Scale = 1;
						dmMem.i64Displacement = int64_t( ui64Imm8 );
						dmMem.ui8DisplacementBytes = 1;
						doOp.ui32Flags |= MX_DOF_INDEXED;
						break;
					}
					case MX_A_ABS : {
						dmMem.ui32Flags = MX_DMF_ABSOLUTE | MX_DMF_ADDRESS_KNOWN;
						dmMem.i64Displacement = int64_t( ui64Abs );
						dmMem.ui64Address = ui64Abs;
						dmMem.ui8DisplacementBytes = 2;
						doOp.ui32Flags |= MX_DOF_CONSTANT_ADDRESS;
						break;
					}
					case MX_A_ABX : {}
					case MX_A_ABY : {
						dmMem.ui32Flags = MX_DMF_DISPLACEMENT | MX_DMF_INDEX;
						dmMem.rIndex = Register( (oOp.ui8Mode == MX_A_ABX) ? MX_R_X : MX_R_Y );
						dmMem.ui8Scale = 1;
						dmMem.i64Displacement = int64_t( ui64Abs );
						dmMem.ui8DisplacementBytes = 2;
						doOp.ui32Flags |= MX_DOF_INDEXED;
						break;
					}
					case MX_A_IND : {
						dmMem.ui32Flags = MX_DMF_ABSOLUTE | MX_DMF_ADDRESS_KNOWN;
						dmMem.i64Displacement = int64_t( ui64Abs );
						dmMem.ui64Address = ui64Abs;
						dmMem.ui8DisplacementBytes = 2;
						doOp.ui32SizeBits = 16;
						doOp.ui8DataKind = MX_DDK_CODE_POINTER;
						doOp.ui8Access = MX_DAS_READ;
						doOp.ui32Flags |= MX_DOF_JUMP_TARGET | MX_DOF_CONSTANT_ADDRESS;
						_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT;
						_diInstruction.ui64Groups |= MX_DG_LOAD;
						if ( (ui64Abs & 0xFF) == 0xFF ) {
							dmMem.ui32Flags |= MX_DMF_WRAPS_PAGE;
							_diInstruction.ui64Warnings |= MX_DW_PAGE_WRAP | MX_DW_CPU_BUG;
						}
						break;
					}
					case MX_A_IZX : {
						dmMem.ui32Flags = MX_DMF_DISPLACEMENT | MX_DMF_INDEX | MX_DMF_DIRECT_PAGE | MX_DMF_INDIRECT | MX_DMF_PRE_INDEXED | MX_DMF_WRAPS_PAGE;
						dmMem.rIndex = Register( MX_R_X );
						dmMem.ui8Scale = 1;
						dmMem.i64Displacement = int64_t( ui64Imm8 );
						dmMem.ui8DisplacementBytes = 1;
						doOp.ui32Flags |= MX_DOF_INDEXED;
						break;
					}
					case MX_A_IZY : {
						dmMem.ui32Flags = MX_DMF_DISPLACEMENT | MX_DMF_INDEX | MX_DMF_DIRECT_PAGE | MX_DMF_INDIRECT | MX_DMF_POST_INDEXED;
						dmMem.rIndex = Register( MX_R_Y );
						dmMem.ui8Scale = 1;
						dmMem.i64Displacement = int64_t( ui64Imm8 );
						dmMem.ui8DisplacementBytes = 1;
						doOp.ui32Flags |= MX_DOF_INDEXED;
						if ( ui64Imm8 == 0xFF ) {
							dmMem.ui32Flags |= MX_DMF_WRAPS_PAGE;
							_diInstruction.ui64Warnings |= MX_DW_PAGE_WRAP;
						}
						break;
					}
					default : {}
				}
				if ( ui8Mem == MX_MA_WRITE || ui8Mem == MX_MA_RMW ) { doOp.ui32Flags |= MX_DOF_DESTINATION; }
				AddOperand( _diInstruction, doOp );
				break;
			}
		}
		_diInstruction.ui8ExplicitOperands = _diInstruction.ui8OperandCount;

		switch ( sSem.ui8Flow ) {
			case MX_DFL_JUMP : {
				if ( oOp.ui8Mode == MX_A_ABS ) { _diInstruction.ui32FlowFlags |= MX_DFF_ABSOLUTE; }
				break;
			}
			case MX_DFL_INTERRUPT : {
				_diInstruction.ui32FlowFlags |= MX_DFF_INDIRECT | MX_DFF_FALLS_THROUGH;
				break;
			}
			case MX_DFL_HALT : {
				_diInstruction.ui64Warnings |= MX_DW_HALTS;
				break;
			}
			default : {}
		}
		if ( _ui8Level == MX_DDL_INFO ) { return _diInstruction.ui32Errors == MX_DER_NONE; }

		uint8_t ui8FlagsRead = sSem.ui8FlagsRead;
		if ( m_ui32Architecture == MX_DA_2A03 ) { ui8FlagsRead &= uint8_t( ~MX_P_D ); }
		_diInstruction.ui64FlagsRead = StatusToFlags( ui8FlagsRead );
		_diInstruction.ui64FlagsWritten = StatusToFlags( sSem.ui8FlagsWritten );
		_diInstruction.ui64FlagsSet = StatusToFlags( sSem.ui8FlagsSet );
		_diInstruction.ui64FlagsCleared = StatusToFlags( sSem.ui8FlagsCleared );
		if ( oOp.ui8Mnemonic == MX_M_ARR || oOp.ui8Mnemonic == MX_M_XAA || oOp.ui8Mnemonic == MX_M_AXS ) {
			_diInstruction.ui64FlagsUndefined = bUnstable ? _diInstruction.ui64FlagsWritten : 0;
		}

		uint8_t ui8RegsRead = sSem.ui8RegsRead, ui8RegsWritten = sSem.ui8RegsWritten;
		if ( oOp.ui8Mode == MX_A_ACC ) {
			ui8RegsRead |= ui8RA;
			ui8RegsWritten |= ui8RA;
		}
		if ( ui8FlagsRead ) { ui8RegsRead |= ui8RP; }
		if ( sSem.ui8FlagsWritten ) { ui8RegsWritten |= ui8RP; }
		switch ( oOp.ui8Mode ) {
			case MX_A_ZPX : {}
			case MX_A_ABX : {}
			case MX_A_IZX : { ui8RegsRead |= ui8RX; break; }
			case MX_A_ZPY : {}
			case MX_A_ABY : {}
			case MX_A_IZY : { ui8RegsRead |= ui8RY; break; }
			default : {}
		}
		for ( uint8_t I = 0; I < MX_R_TOTAL; ++I ) {
			if ( ui8RegsRead & (1U << I) ) { AddRead( _diInstruction, Register( I ) ); }
			if ( ui8RegsWritten & (1U << I) ) { AddWritten( _diInstruction, Register( I ) ); }
		}

		if ( ui8Mem == MX_MA_READ || ui8Mem == MX_MA_RMW || oOp.ui8Mode == MX_A_IND ) { _diInstruction.ui32Effects |= MX_DEF_MEMORY_READ; }
		if ( ui8Mem == MX_MA_WRITE || ui8Mem == MX_MA_RMW ) { _diInstruction.ui32Effects |= MX_DEF_MEMORY_WRITE; }
		if ( sSem.i8Stack < 0 ) { _diInstruction.ui32Effects |= MX_DEF_STACK_WRITE; }
		if ( sSem.i8Stack > 0 ) { _diInstruction.ui32Effects |= MX_DEF_STACK_READ; }
		if ( sSem.ui8FlagsCleared & MX_P_I ) {
			_diInstruction.ui32Effects |= MX_DEF_INTERRUPTS_ON;
			_diInstruction.ui64Warnings |= MX_DW_INTERRUPTS;
		}
		if ( sSem.ui8FlagsSet & MX_P_I ) {
			_diInstruction.ui32Effects |= MX_DEF_INTERRUPTS_OFF;
			if ( oOp.ui8Mnemonic == MX_M_SEI ) { _diInstruction.ui64Warnings |= MX_DW_INTERRUPTS; }
		}
		if ( oOp.ui8Mnemonic == MX_M_PLP || oOp.ui8Mnemonic == MX_M_RTI ) { _diInstruction.ui32Effects |= MX_DEF_INTERRUPTS_ON | MX_DEF_INTERRUPTS_OFF | MX_DEF_DECIMAL_CHANGE; }
		if ( (sSem.ui8FlagsSet | sSem.ui8FlagsCleared) & MX_P_D ) { _diInstruction.ui32Effects |= MX_DEF_DECIMAL_CHANGE; }
		if ( sSem.ui8Flow == MX_DFL_HALT ) { _diInstruction.ui32Effects |= MX_DEF_HALT; }
		_diInstruction.i64StackChange = sSem.i8Stack;
		_diInstruction.bStackKnown = true;

		MX_DIS_TIMING & dtTime = _diInstruction.tTiming;
		dtTime.ui16Cycles = oOp.ui8Cycles;
		dtTime.ui16CyclesMax = oOp.ui8Cycles;
		if ( oOp.ui8Flags & MX_OF_PAGE ) {
			dtTime.ui16PageCross = 1;
			dtTime.ui16CyclesMax = uint16_t( oOp.ui8Cycles + 1 );
		}
		if ( oOp.ui8Mode == MX_A_REL ) {
			const uint64_t ui64Target = _diInstruction.oOperands[0].ui64Value;
			dtTime.ui16BranchTaken = ((ui64Target & 0xFF00) != (_diInstruction.ui64NextAddress & 0xFF00)) ? 2 : 1;
			dtTime.ui16CyclesMax = uint16_t( oOp.ui8Cycles + dtTime.ui16BranchTaken );
		}
		dtTime.ui8MemoryReads = uint8_t( ui8Len + ((ui8Mem == MX_MA_READ || ui8Mem == MX_MA_RMW) ? 1 : 0) + ((oOp.ui8Mode == MX_A_IND || oOp.ui8Mode == MX_A_IZX || oOp.ui8Mode == MX_A_IZY) ? 2 : 0) );
		dtTime.ui8MemoryWrites = uint8_t( ((ui8Mem == MX_MA_WRITE) ? 1 : 0) + ((ui8Mem == MX_MA_RMW) ? 2 : 0) + ((sSem.i8Stack < 0) ? uint8_t( -sSem.i8Stack ) : 0) );
		dtTime.bKnown = true;

		MX_DIS_FIELD dfField;
		dfField.ui16BitOffset = 0;
		dfField.ui16Bits = 8;
		dfField.ui8Kind = MX_DFK_OPCODE;
		AddField( _diInstruction, dfField );
		if ( ui8Len > 1 ) {
			dfField.ui16BitOffset = 8;
			dfField.ui16Bits = uint16_t( (ui8Len - 1) * 8 );
			dfField.ui8Operand = 0;
			switch ( oOp.ui8Mode ) {
				case MX_A_IMM : { dfField.ui8Kind = MX_DFK_IMMEDIATE; break; }
				case MX_A_REL : { dfField.ui8Kind = MX_DFK_RELATIVE; break; }
				case MX_A_ZP : {}
				case MX_A_ZPX : {}
				case MX_A_ZPY : {}
				case MX_A_IZX : {}
				case MX_A_IZY : { dfField.ui8Kind = MX_DFK_DIRECT; break; }
				default : { dfField.ui8Kind = MX_DFK_ADDRESS; break; }
			}
			AddField( _diInstruction, dfField );
		}
		if ( ui8Len == 3 ) {
			MX_DIS_FIXUP dfFixup;
			dfFixup.ui8Offset = 1;
			dfFixup.ui8Bytes = 2;
			dfFixup.ui8Kind = MX_DFX_ABSOLUTE;
			dfFixup.ui8Operand = 0;
			AddFixup( _diInstruction, dfFixup );
		}
		return _diInstruction.ui32Errors == MX_DER_NONE;
	}

	/**
	 * Determines whether bytes are padding (a run of NOP ($EA) leading up to an alignment).
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _dcContext Where the bytes are.
	 * \param _ui32Align The alignment the padding leads up to (a power of 2), or 0.
	 * \return Returns 1 if the first byte is padding, otherwise 0.
	 **/
	size_t CDisasm6502::IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const {
		if ( !_pui8Bytes || !_sSize || _pui8Bytes[0] != 0xEA ) { return 0; }
		if ( _ui32Align > 1 && (_dcContext.ui64Address & (_ui32Align - 1)) == 0 ) { return 0; }
		return 1;
	}

	/**
	 * Gets the size of an addressing mode.
	 *
	 * \param _ui8Mode The MX_ADDRESSING_MODES value.
	 * \return Returns the size of instructions using the mode, in bytes.
	 **/
	uint8_t CDisasm6502::ModeSize( uint8_t _ui8Mode ) {
		switch ( _ui8Mode ) {
			case MX_A_IMP : {}
			case MX_A_ACC : { return 1; }
			case MX_A_ABS : {}
			case MX_A_ABX : {}
			case MX_A_ABY : {}
			case MX_A_IND : { return 3; }
			default : { return 2; }
		}
	}

	/**
	 * Makes the description of a register.
	 *
	 * \param _ui8Register The MX_REGISTERS value.
	 * \return Returns the register.
	 **/
	MX_DIS_REGISTER CDisasm6502::Register( uint8_t _ui8Register ) {
		MX_DIS_REGISTER drReg;
		if ( _ui8Register >= MX_R_TOTAL ) { return drReg; }
		drReg.ui32Id = _ui8Register;
		drReg.ui32Parent = _ui8Register;
		drReg.ui16Index = _ui8Register;
		drReg.ui16SizeBits = (_ui8Register == MX_R_PC) ? 16 : 8;
		switch ( _ui8Register ) {
			case MX_R_A : { drReg.ui8Class = MX_DRC_ACCUMULATOR; break; }
			case MX_R_X : {}
			case MX_R_Y : { drReg.ui8Class = MX_DRC_INDEX; break; }
			case MX_R_S : { drReg.ui8Class = MX_DRC_STACK_POINTER; break; }
			case MX_R_P : { drReg.ui8Class = MX_DRC_STATUS; break; }
			default : { drReg.ui8Class = MX_DRC_PROGRAM_COUNTER; break; }
		}
		return drReg;
	}

	/**
	 * Converts status bits to MX_DIS_STATUS_FLAGS.
	 *
	 * \param _ui8Bits The MX_STATUS_BITS.
	 * \return Returns the MX_DIS_STATUS_FLAGS.
	 **/
	uint64_t CDisasm6502::StatusToFlags( uint8_t _ui8Bits ) {
		uint64_t ui64Ret = 0;
		if ( _ui8Bits & MX_P_C ) { ui64Ret |= MX_DSF_CARRY; }
		if ( _ui8Bits & MX_P_Z ) { ui64Ret |= MX_DSF_ZERO; }
		if ( _ui8Bits & MX_P_I ) { ui64Ret |= MX_DSF_INTERRUPT; }
		if ( _ui8Bits & MX_P_D ) { ui64Ret |= MX_DSF_DECIMAL; }
		if ( _ui8Bits & MX_P_B ) { ui64Ret |= MX_DSF_BREAK; }
		if ( _ui8Bits & MX_P_V ) { ui64Ret |= MX_DSF_OVERFLOW; }
		if ( _ui8Bits & MX_P_N ) { ui64Ret |= MX_DSF_NEGATIVE; }
		return ui64Ret;
	}

}	// namespace mx
