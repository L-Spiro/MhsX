#pragma once

#include "../MXMhsX.h"
#include "MXAssemblerBase.h"
#include "MXDisasmX86.h"
#include "MXDisasmX86Formatter.h"

#include <map>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerX86
	 * \brief The x86 assembler: 16-bit, 32-bit, and 64-bit code in Intel (MASM) syntax, the syntax the x86 formatter writes.
	 *
	 * The assembler learns the encodings from the decoder: the first time a mode is used, every opcode of every map (legacy, VEX, XOP,
	 *	and EVEX, with each mandatory prefix and each W and L) is decoded with test values in its fields, which tells which field holds
	 *	each operand.  To assemble a line, the encodings whose mnemonic matches are filled with the line's operands, and each result is
	 *	decoded again and kept only if the decoder reads back exactly what was written.  Whatever the decoder decodes can therefore be
	 *	assembled, and no encoding is made that disassembles to anything else.
	 **/
	class CAssemblerX86 : public CAssemblerBase {
	public :
		CAssemblerX86( uint32_t _ui32Architecture = MX_DA_X86_64 );
		virtual ~CAssemblerX86();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The syntax (MX_DIS_SYNTAX).
		 * \return Returns true for MX_DSY_NATIVE and MX_DSY_INTEL_MASM.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_INTEL_MASM; }

		/**
		 * Assembles one instruction.
		 *
		 * \param _wsText The instruction.
		 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) to assemble.
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Addresses of names, or nullptr.
		 * \param _vModels Receives the encodings, the preferred one first.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if at least one encoding was made.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const override;

		/**
		 * Gets NOP instructions that fill a space.
		 *
		 * \param _sSize The number of bytes to fill.
		 * \param _dcContext Where and in which mode.
		 * \param _vBytes Receives the bytes (one 90h NOP per byte).
		 * \return Returns true.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const override;

		/**
		 * Builds the encodings of a mode now rather than on first use (they take a fraction of a second to learn).
		 **/
		void														Prepare() const;

		/**
		 * Gets the number of encodings learned for the mode.
		 *
		 * \return Returns the number of encodings.
		 **/
		size_t														Encodings() const;


	protected :
		// == Enumerations.
		/** Kinds of encodings. */
		enum MX_TEMPLATE_KINDS : uint8_t {
			MX_TK_LEGACY,																			/**< Legacy (optional REX). */
			MX_TK_VEX,																				/**< VEX (C4/C5). */
			MX_TK_XOP,																				/**< XOP (8F). */
			MX_TK_EVEX,																				/**< EVEX (62). */
		};

		/** Forms of the ModRM byte. */
		enum MX_FORMS : uint8_t {
			MX_F_NONE,																				/**< No ModRM byte. */
			MX_F_REG,																				/**< ModRM.mod is 3. */
			MX_F_MEM,																				/**< ModRM.mod is not 3. */
		};

		/** Where an operand is encoded. */
		enum MX_SLOT_KINDS : uint8_t {
			MX_SK_FIXED,																			/**< Not encoded (implicit, or fixed by the opcode). */
			MX_SK_REG,																				/**< ModRM.reg. */
			MX_SK_RM,																				/**< ModRM.rm (a register). */
			MX_SK_MEM,																				/**< ModRM.rm (memory). */
			MX_SK_VVVV,																				/**< VEX/EVEX/XOP vvvv. */
			MX_SK_OPREG,																			/**< The low 3 bits of the opcode. */
			MX_SK_IMM,																				/**< An immediate after the address. */
			MX_SK_REL,																				/**< A relative destination after the address. */
			MX_SK_MOFFS,																			/**< An absolute address after the opcode (A0 to A3). */
			MX_SK_FAR,																				/**< A far address (selector and offset). */
			MX_SK_IS4,																				/**< A register in bits 7 to 4 of an immediate byte. */
		};

		/** Legacy prefix sets of encodings. */
		enum MX_PREFIX_SETS : uint8_t {
			MX_PS_NONE,																				/**< No prefix. */
			MX_PS_66,																				/**< 66. */
			MX_PS_F3,																				/**< F3. */
			MX_PS_F2,																				/**< F2. */
			MX_PS_66_F3,																			/**< 66 F3. */
			MX_PS_66_F2,																			/**< 66 F2. */
			MX_PS_67,																				/**< 67 (one-byte opcodes only). */
			MX_PS_66_67,																			/**< 66 67 (one-byte opcodes only). */
			MX_PS_TOTAL,																			/**< The number of prefix sets. */
		};

		/** Kinds of parsed operands. */
		enum MX_OPERAND_KINDS : uint8_t {
			MX_OK_NONE,																				/**< None. */
			MX_OK_REGISTER,																			/**< A register. */
			MX_OK_CONSTANT,																			/**< A constant (immediate or destination). */
			MX_OK_MEMORY,																			/**< Memory. */
			MX_OK_FAR,																				/**< A far address (selector:offset). */
			MX_OK_ROUNDING,																			/**< An AVX-512 rounding mode or {sae}. */
		};

		/** Kinds of instruction prefixes written before the mnemonic. */
		enum MX_LINE_PREFIXES : uint8_t {
			MX_LP_LOCK,																				/**< LOCK. */
			MX_LP_REP,																				/**< REP, REPE, REPZ. */
			MX_LP_REPNE,																			/**< REPNE, REPNZ. */
			MX_LP_XACQUIRE,																			/**< XACQUIRE. */
			MX_LP_XRELEASE,																			/**< XRELEASE. */
			MX_LP_BND,																				/**< BND. */
			MX_LP_NOTRACK,																			/**< NOTRACK. */
			MX_LP_TOTAL,																			/**< The number of prefixes. */
		};

		/** Groups of registers that can take each other's places. */
		enum MX_REGISTER_GROUPS : uint8_t {
			MX_RG_OTHER,																			/**< Not encodable. */
			MX_RG_GPR8,																				/**< 8-bit general registers. */
			MX_RG_GPR16,																			/**< 16-bit general registers. */
			MX_RG_GPR32,																			/**< 32-bit general registers. */
			MX_RG_GPR64,																			/**< 64-bit general registers. */
			MX_RG_SEGMENT,																			/**< Segment registers. */
			MX_RG_ST,																				/**< x87 registers. */
			MX_RG_CONTROL,																			/**< Control registers. */
			MX_RG_DEBUG,																			/**< Debug registers. */
			MX_RG_TEST,																				/**< Test registers. */
			MX_RG_MMX,																				/**< MMX registers. */
			MX_RG_XMM,																				/**< XMM registers. */
			MX_RG_YMM,																				/**< YMM registers. */
			MX_RG_ZMM,																				/**< ZMM registers. */
			MX_RG_MASK,																				/**< Mask registers. */
			MX_RG_TILE,																				/**< AMX tiles. */
		};

		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_L_OPERANDS													= 5,					/**< The most explicit operands of an encoding. */
			MX_L_TAIL														= 12,					/**< The most bytes after the address. */
		};


		// == Types.
		/** An operand's place in an encoding. */
		struct MX_SLOT {
			uint16_t												ui16Bits = 0;		/**< The size of the register in the slot, in bits. */
			uint8_t													ui8Kind = MX_SK_FIXED;	/**< MX_SLOT_KINDS. */
			uint8_t													ui8Offset = 0;		/**< The offset in the tail (MX_SK_IMM, MX_SK_REL, MX_SK_MOFFS, MX_SK_FAR, MX_SK_IS4). */
			uint8_t													ui8Size = 0;		/**< The size in the tail (for MX_SK_FAR, of the offset). */
			uint8_t													ui8Class = 0;		/**< The MX_REGISTER_GROUPS group of the register in the slot. */
		};

		/** An encoding learned from the decoder. */
		struct MX_TEMPLATE {
			MX_SLOT													sSlots[MX_L_OPERANDS];	/**< The slots of the explicit operands. */
			uint8_t													ui8Shown[MX_L_OPERANDS];	/**< The explicit operands the formatter shows, in order. */
			uint8_t													ui8ShownLong[MX_L_OPERANDS];	/**< The explicit operands the formatter shows with long string forms, in order. */
			uint16_t												ui16Mnemonic = 0;	/**< The decoder's mnemonic. */
			uint8_t													ui8Kind = MX_TK_LEGACY;	/**< MX_TEMPLATE_KINDS. */
			uint8_t													ui8Prefixes = MX_PS_NONE;	/**< MX_PREFIX_SETS (legacy). */
			uint8_t													ui8Map = 0;			/**< The opcode map (legacy: 0 none, 1 0F, 2 0F38, 3 0F3A). */
			uint8_t													ui8Opcode = 0;		/**< The opcode. */
			uint8_t													ui8W = 0;			/**< REX.W (legacy) or VEX/EVEX/XOP W. */
			uint8_t													ui8L = 0;			/**< VEX L or EVEX L'L. */
			uint8_t													ui8Pp = 0;			/**< VEX/EVEX/XOP pp. */
			uint8_t													ui8Form = MX_F_NONE;	/**< MX_FORMS. */
			uint8_t													ui8Reg = 0xFF;		/**< ModRM.reg if fixed, else 0xFF. */
			uint8_t													ui8Rm = 0xFF;		/**< ModRM.rm if fixed (MX_F_REG), else 0xFF. */
			uint8_t													ui8Tail = 0;		/**< The bytes after the address. */
			uint8_t													ui8Suffix = 0;		/**< The fixed first byte of the tail (3DNow!), if bSuffix. */
			uint8_t													ui8Operands = 0;	/**< The explicit operands. */
			uint8_t													ui8ShownCount = 0;	/**< The operands the formatter shows. */
			uint8_t													ui8ShownLongCount = 0;	/**< The operands the formatter shows with long string forms. */
			bool													bSuffix = false;	/**< True if the first byte of the tail is part of the opcode (3DNow!). */
			bool													bVsib = false;		/**< True if the memory operand has a vector index (VSIB). */
		};

		/** A template reached through a pseudo-mnemonic that stands for one immediate (CMPEQPS is CMPPS with 0). */
		struct MX_ENTRY {
			uint32_t												ui32Template = 0;	/**< The index of the template. */
			int16_t													i16Immediate = -1;	/**< The immediate the name stands for, or -1. */
		};

		/** The encodings of one mode. */
		struct MX_TABLES {
			std::vector<MX_TEMPLATE>								vTemplates;			/**< The encodings. */
			std::map<std::wstring, std::vector<MX_ENTRY>>			mByName;			/**< Encodings by canonical mnemonic. */
		};

		/** A parsed operand. */
		struct MX_OPERAND {
			MX_VALUE												vValue;				/**< The value (MX_OK_CONSTANT), the address (MX_OK_MEMORY), or the offset (MX_OK_FAR). */
			std::wstring											wsText;				/**< The text (MX_OK_ROUNDING), in lower case without braces. */
			uint64_t												ui64Selector = 0;	/**< The selector (MX_OK_FAR). */
			uint32_t												ui32Register = MX_DV_NO_REGISTER;	/**< The register (MX_OK_REGISTER). */
			uint32_t												ui32Segment = MX_DV_NO_REGISTER;	/**< The segment written (MX_OK_MEMORY). */
			uint32_t												ui32SizeBits = 0;	/**< The size written (MX_OK_MEMORY), or 0. */
			uint32_t												ui32Mask = MX_DV_NO_REGISTER;	/**< The {k} mask register. */
			uint32_t												ui32Start = 0;		/**< The first character. */
			uint32_t												ui32End = 0;		/**< One past the last character. */
			uint16_t												ui16Broadcast = 0;	/**< The {1toN} broadcast (0xFFFF for BCST without N), or 0. */
			uint8_t													ui8Kind = MX_OK_NONE;	/**< MX_OPERAND_KINDS. */
			bool													bZeroing = false;	/**< True for {z}. */
			bool													bBrackets = false;	/**< True if the memory was written in brackets. */
		};

		/** A parsed line. */
		struct MX_LINE {
			std::vector<MX_OPERAND>									vOperands;			/**< The operands. */
			std::wstring											wsMnemonic;			/**< The canonical mnemonic. */
			uint8_t													ui8Prefixes[MX_LP_TOTAL] = {};	/**< The prefixes written, in order (1-based position, 0 if absent). */
			uint32_t												ui32MnemonicStart = 0;	/**< The first character of the mnemonic. */
			uint32_t												ui32MnemonicEnd = 0;	/**< One past the mnemonic. */
			bool													bShort = false;		/**< SHORT was written. */
			bool													bNear = false;		/**< NEAR was written. */
			bool													bFar = false;		/**< FAR was written. */
		};

		/** A memory operand's encoding. */
		struct MX_MEM_ENCODING {
			uint8_t													ui8Disp[8] = {};	/**< The displacement bytes. */
			uint8_t													ui8Mod = 0;			/**< ModRM.mod. */
			uint8_t													ui8Rm = 0;			/**< ModRM.rm. */
			uint8_t													ui8Sib = 0;			/**< The SIB byte. */
			uint8_t													ui8DispSize = 0;	/**< The displacement bytes. */
			uint8_t													ui8Base = 0;		/**< The base register number (bit 3 goes to REX.B). */
			uint8_t													ui8Index = 0;		/**< The index register number (bit 3 to REX.X, bit 4 to EVEX.V'). */
			uint8_t													ui8Disp8Scale = 1;	/**< The EVEX compressed-displacement scale assumed. */
			bool													bSib = false;		/**< True if a SIB byte follows. */
			bool													bAddress67 = false;	/**< True if the address size is overridden. */
			bool													bRipRelative = false;	/**< True if the displacement is relative to the next instruction. */
			bool													bRex = false;		/**< True if the encoding needs REX (no AH to BH). */
			int64_t													i64Target = 0;		/**< The address of a RIP-relative operand. */
		};

		/** The values of the fields of an encoding. */
		struct MX_FIELDS {
			MX_MEM_ENCODING											meMem;				/**< The memory (MX_F_MEM). */
			uint8_t													ui8Tail[MX_L_TAIL] = {};	/**< The bytes after the address. */
			uint8_t													ui8Pre[8] = {};		/**< Prefixes before the encoding's own (LOCK, REP, segment). */
			uint8_t													ui8PreCount = 0;	/**< The prefixes in ui8Pre. */
			uint8_t													ui8Reg = 0;			/**< ModRM.reg (bits 3 and 4 go to R and R'). */
			uint8_t													ui8Rm = 0;			/**< ModRM.rm of the register form (bit 3 to B, bit 4 to EVEX.X). */
			uint8_t													ui8Vvvv = 0;		/**< vvvv (bit 4 to EVEX.V'). */
			uint8_t													ui8OpReg = 0;		/**< The register in the opcode (bit 3 to REX.B). */
			uint8_t													ui8Aaa = 0;			/**< The EVEX mask register. */
			uint8_t													ui8Ll = 0xFF;		/**< The EVEX L'L to use rather than the template's, or 0xFF. */
			bool													bZ = false;			/**< EVEX.z. */
			bool													bB = false;			/**< EVEX.b. */
			bool													bForceRex = false;	/**< A REX prefix is needed (SPL to DIL). */
			bool													bNoRex = false;		/**< A REX prefix must not be used (AH to BH). */
			bool													bVex3 = false;		/**< Use the 3-byte VEX form even if the 2-byte form would do. */
		};


		// == Members.
		/** The instruction set (MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64). */
		uint32_t													m_ui32Architecture;


		// == Functions.
		/**
		 * Reads a register name.
		 *
		 * \param _pParser The parser.
		 * \param _wsLower The name, in lower case.
		 * \param _ui32Register Receives the register.
		 * \return Returns true if the name is a register.
		 **/
		virtual bool												ReadRegister( CParser &_pParser, const std::wstring &_wsLower, uint32_t &_ui32Register ) const override;

		/**
		 * Gets the encodings of the mode, learning them on first use.
		 *
		 * \return Returns the tables.
		 **/
		const MX_TABLES &											Tables() const;

		/**
		 * Learns the encodings of a mode from the decoder.
		 *
		 * \param _ui32Architecture The mode.
		 * \param _tTables Receives the encodings.
		 **/
		static void													Learn( uint32_t _ui32Architecture, MX_TABLES &_tTables );

		/**
		 * Learns the encodings of one opcode.
		 *
		 * \param _dxDecoder The decoder.
		 * \param _tBase The opening (kind, prefixes, map, opcode, W, L, pp).
		 * \param _tTables Receives the encodings.
		 * \param _bOpReg Set to true if the opcode and the next 7 hold one instruction with a register in the low 3 bits.
		 **/
		static void													LearnOpcode( const CDisasmX86 &_dxDecoder, const MX_TEMPLATE &_tBase, MX_TABLES &_tTables, bool &_bOpReg );

		/**
		 * Finds the slots of a template from two decodings with different test values.
		 *
		 * \param _dxDecoder The decoder.
		 * \param _tTemplate The template (receives the slots).
		 * \param _ui8RegA The ModRM.reg of the first decoding.
		 * \param _ui8RegB The ModRM.reg of the second decoding.
		 * \param _diA Receives the first decoding.
		 * \return Returns true if every explicit operand was placed.
		 **/
		static bool													FindSlots( const CDisasmX86 &_dxDecoder, MX_TEMPLATE &_tTemplate, uint8_t _ui8RegA, uint8_t _ui8RegB, MX_DIS_INSTRUCTION &_diA );

		/**
		 * Adds a template to the tables under its names.
		 *
		 * \param _dxDecoder The decoder.
		 * \param _tTemplate The template.
		 * \param _diProbe A decoding of the template.
		 * \param _tTables The tables.
		 **/
		static void													AddTemplate( const CDisasmX86 &_dxDecoder, MX_TEMPLATE &_tTemplate, const MX_DIS_INSTRUCTION &_diProbe, MX_TABLES &_tTables );

		/**
		 * Fills fields with the test values learning uses.
		 *
		 * \param _ui32Architecture The mode.
		 * \param _tTemplate The template.
		 * \param _fFields Receives the fields.
		 **/
		static void													ProbeFields( uint32_t _ui32Architecture, const MX_TEMPLATE &_tTemplate, MX_FIELDS &_fFields );

		/**
		 * Determines whether a legacy template's 66, F2, F3, or REX.W prefix changes nothing, or is a REP-style prefix the line writes
		 *	itself.
		 *
		 * \param _dxDecoder The decoder.
		 * \param _tTemplate The template.
		 * \param _diProbe A decoding of the template.
		 * \return Returns true if the template should not be kept.
		 **/
		static bool													Redundant( const CDisasmX86 &_dxDecoder, const MX_TEMPLATE &_tTemplate, const MX_DIS_INSTRUCTION &_diProbe );

		/**
		 * Encodes a template with field values.
		 *
		 * \param _ui32Architecture The mode.
		 * \param _tTemplate The template.
		 * \param _fFields The fields.
		 * \param _pui8Dst Receives the bytes (at least 32).
		 * \param _ui8TailPos Receives the offset of the tail.
		 * \return Returns the length, or 0 if the fields cannot be encoded.
		 **/
		static uint8_t												Encode( uint32_t _ui32Architecture, const MX_TEMPLATE &_tTemplate, const MX_FIELDS &_fFields, uint8_t * _pui8Dst, uint8_t &_ui8TailPos );

		/**
		 * Decodes bytes for learning.
		 *
		 * \param _dxDecoder The decoder.
		 * \param _pui8Bytes The bytes.
		 * \param _ui8Size The number of bytes.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction is valid, has no ignored prefixes, and is not only decoded for its length.
		 **/
		static bool													ProbeDecode( const CDisasmX86 &_dxDecoder, const uint8_t * _pui8Bytes, uint8_t _ui8Size, MX_DIS_INSTRUCTION &_diInstruction );

		/**
		 * Gets the canonical names of a decoded instruction (its formatted mnemonic and the decoder's name).
		 *
		 * \param _diInstruction The instruction.
		 * \param _vNames Receives the names.
		 * \param _vShown Receives the explicit operands the formatter shows (may be nullptr).
		 * \param _vPrefixes Receives the canonical prefixes shown (may be nullptr).
		 * \param _bFar Receives true if the formatter shows FAR (may be nullptr).
		 * \param _vShownLong Receives the explicit operands the formatter shows with long string forms (may be nullptr).
		 **/
		static void													Names( const MX_DIS_INSTRUCTION &_diInstruction, std::vector<std::wstring> &_vNames, std::vector<uint8_t> * _vShown, std::vector<uint8_t> * _vPrefixes, bool * _bFar,
			std::vector<uint8_t> * _vShownLong = nullptr );

		/**
		 * Maps a mnemonic or prefix to its canonical name (JZ to JE, REPE to REP).
		 *
		 * \param _wsLower The name in lower case.
		 * \return Returns the canonical name.
		 **/
		static std::wstring											Canonical( const std::wstring &_wsLower );

		/**
		 * Gets the MX_LINE_PREFIXES value of a canonical prefix name.
		 *
		 * \param _wsCanonical The name.
		 * \return Returns the prefix, or MX_LP_TOTAL.
		 **/
		static uint8_t												PrefixOf( const std::wstring &_wsCanonical );

		/**
		 * Gets the size, in bits, of a size keyword (DWORD).
		 *
		 * \param _wsLower The keyword.
		 * \return Returns the size, or 0 if the word is not a size keyword.
		 **/
		static uint32_t												SizeKeyword( const std::wstring &_wsLower );

		/**
		 * Parses a line.
		 *
		 * \param _pParser The parser.
		 * \param _lLine Receives the line.
		 * \return Returns true if the line was parsed.
		 **/
		bool														ParseLine( CParser &_pParser, MX_LINE &_lLine ) const;

		/**
		 * Parses an operand.
		 *
		 * \param _pParser The parser.
		 * \param _lLine The line (receives SHORT, NEAR, and FAR).
		 * \param _oOperand Receives the operand.
		 * \return Returns true if the operand was parsed.
		 **/
		bool														ParseOperand( CParser &_pParser, MX_LINE &_lLine, MX_OPERAND &_oOperand ) const;

		/**
		 * Parses {k1}, {z}, {1to16}, {rn-sae}, and the like after an operand.
		 *
		 * \param _pParser The parser.
		 * \param _oOperand The operand.
		 * \param _vExtra Receives rounding operands written as decorators.
		 * \return Returns true if the decorators were parsed.
		 **/
		bool														ParseDecorators( CParser &_pParser, MX_OPERAND &_oOperand, std::vector<MX_OPERAND> &_vExtra ) const;

		/**
		 * Gets the encodings of a memory operand.
		 *
		 * \param _oOperand The operand.
		 * \param _tTemplate The template.
		 * \param _ui64Address The address of the instruction.
		 * \param _vEncodings Receives the encodings.
		 **/
		void														EncodeMemory( const MX_OPERAND &_oOperand, const MX_TEMPLATE &_tTemplate, uint64_t _ui64Address, std::vector<MX_MEM_ENCODING> &_vEncodings ) const;

		/**
		 * Gets a register's number within its class and whether it needs or forbids REX.
		 *
		 * \param _ui32Register The register.
		 * \param _ui8Number Receives the number.
		 * \param _bNeedsRex Receives true for SPL to DIL.
		 * \param _bNoRex Receives true for AH to BH.
		 * \return Returns true if the register is valid.
		 **/
		static bool													RegisterNumber( uint32_t _ui32Register, uint8_t &_ui8Number, bool &_bNeedsRex, bool &_bNoRex );

		/**
		 * Gets the group of a register: the registers that can take its place in an encoding.
		 *
		 * \param _ui32Register The register.
		 * \return Returns an MX_REGISTER_GROUPS value.
		 **/
		static uint8_t												RegisterGroup( uint32_t _ui32Register );

		/**
		 * Compares a parsed operand with a decoded one.
		 *
		 * \param _oOperand The parsed operand.
		 * \param _doDecoded The decoded operand.
		 * \param _diInstruction The decoded instruction.
		 * \return Returns true if they are the same.
		 **/
		bool														SameOperand( const MX_OPERAND &_oOperand, const MX_DIS_OPERAND &_doDecoded, const MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Determines whether decoded bytes say exactly what the line says.
		 *
		 * \param _lLine The line.
		 * \param _diInstruction The decoded instruction.
		 * \return Returns true if they match.
		 **/
		bool														Verify( const MX_LINE &_lLine, const MX_DIS_INSTRUCTION &_diInstruction ) const;

		/**
		 * Tries one template.
		 *
		 * \param _lLine The line.
		 * \param _tTemplate The template.
		 * \param _i16Immediate The immediate fixed by a pseudo-mnemonic, or -1.
		 * \param _dcContext The context.
		 * \param _dxVerifier The decoder that checks the results.
		 * \param _vModels Receives the encodings that check out.
		 * \param _ui32Reason Receives why nothing was made (an MX_DIS_ASM_ERRORS value), if it is more telling than before.
		 **/
		void														Try( const MX_LINE &_lLine, const MX_TEMPLATE &_tTemplate, int16_t _i16Immediate, const MX_DIS_CONTEXT &_dcContext,
			const CDisasmX86 &_dxVerifier, std::vector<MX_DIS_ASM_MODEL> &_vModels, uint32_t &_ui32Reason ) const;

		/**
		 * Gets the default address size of the mode, in bits.
		 *
		 * \return Returns 16, 32, or 64.
		 **/
		inline uint32_t												AddressBits() const { return m_ui32Architecture == MX_DA_X86_16 ? 16 : (m_ui32Architecture == MX_DA_X86_32 ? 32 : 64); }
	};

}	// namespace mx
