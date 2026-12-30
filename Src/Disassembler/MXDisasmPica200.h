#pragma once

#include "../MXMhsX.h"
#include "MXDisassemblerBase.h"


namespace mx {

	/**
	 * Class CDisasmPica200
	 * \brief Decodes the shader microcode of the DMP PICA200 (the vertex and geometry shader units of the Nintendo 3DS GPU).
	 *
	 * Description: Each instruction is a 32-bit little-endian word.  Arithmetic instructions name an operand descriptor (a
	 *	destination mask and, for each source, a negation bit and a swizzle) by index into a table that is uploaded with the
	 *	program; shader binaries (SHBIN) carry the table, and sources hand it to the decoder with SetData().  Without the table
	 *	the descriptor index is shown instead of masks and swizzles.  Code addresses are byte addresses (instruction index * 4)
	 *	from the start of the program.
	 */
	class CDisasmPica200 : public CDisassemblerBase {
	public :
		CDisasmPica200();
		virtual ~CDisasmPica200();


		// == Enumerations.
		/** Mnemonics. */
		enum MX_MNEMONICS : uint8_t {
			MX_M_INVALID,																			/**< Not an instruction. */
			MX_M_ADD, MX_M_DP3, MX_M_DP4, MX_M_DPH, MX_M_DST, MX_M_EX2, MX_M_LG2, MX_M_LITP,
			MX_M_MUL, MX_M_SGE, MX_M_SLT, MX_M_FLR, MX_M_MAX, MX_M_MIN, MX_M_RCP, MX_M_RSQ,
			MX_M_MOVA, MX_M_MOV, MX_M_DPHI, MX_M_DSTI, MX_M_SGEI, MX_M_SLTI,
			MX_M_BREAK, MX_M_NOP, MX_M_END, MX_M_BREAKC, MX_M_CALL, MX_M_CALLC, MX_M_CALLU, MX_M_IFU,
			MX_M_IFC, MX_M_LOOP, MX_M_EMIT, MX_M_SETEMIT, MX_M_JMPC, MX_M_JMPU, MX_M_CMP, MX_M_MADI, MX_M_MAD,
			MX_M_TOTAL,																				/**< The number of mnemonics. */
		};

		/** Operand layouts. */
		enum MX_FORMS : uint8_t {
			MX_F_NONE,																				/**< No operands (BREAK, NOP, END, EMIT). */
			MX_F_1,																					/**< dst, src1 (7 bits), src2 (5 bits). */
			MX_F_1U,																				/**< dst, src1. */
			MX_F_1I,																				/**< dst, src1 (5 bits), src2 (7 bits). */
			MX_F_MOVA,																				/**< a0 mask, src1. */
			MX_F_CMP,																				/**< src1, x comparison, y comparison, src2. */
			MX_F_BREAKC,																			/**< Condition. */
			MX_F_CALL,																				/**< Destination, instruction count. */
			MX_F_CALLC,																				/**< Condition, destination, instruction count. */
			MX_F_CALLU,																				/**< Boolean uniform, destination, instruction count. */
			MX_F_IFC,																				/**< Condition, ELSE address, end address (only if there is an ELSE block). */
			MX_F_IFU,																				/**< Boolean uniform, ELSE address, end address (only if there is an ELSE block). */
			MX_F_LOOP,																				/**< Integer uniform, the last instruction of the body. */
			MX_F_JMPC,																				/**< Condition, destination. */
			MX_F_JMPU,																				/**< Boolean uniform (or its inverse), destination. */
			MX_F_SETEMIT,																			/**< Vertex ID, flags. */
			MX_F_MAD,																				/**< dst, src1 (5 bits), src2 (7 bits), src3 (5 bits). */
			MX_F_MADI,																				/**< dst, src1 (5 bits), src2 (5 bits), src3 (7 bits). */
			MX_F_TOTAL,																				/**< The number of forms. */
		};

		/** Register IDs.  Source fields hold IDs below 0x80 directly. */
		enum MX_REGISTERS : uint32_t {
			MX_R_V0														= 0x00,					/**< Inputs v0-v15. */
			MX_R_R0														= 0x10,					/**< Temporaries r0-r15. */
			MX_R_C0														= 0x20,					/**< Float uniforms c0-c95. */
			MX_R_O0														= 0x80,					/**< Outputs o0-o15. */
			MX_R_A0														= 0x90,					/**< The address register (both components). */
			MX_R_A0X													= 0x91,					/**< a0.x. */
			MX_R_A0Y													= 0x92,					/**< a0.y. */
			MX_R_AL														= 0x93,					/**< The loop counter. */
			MX_R_B0														= 0xA0,					/**< Boolean uniforms b0-b15. */
			MX_R_I0														= 0xB0,					/**< Integer uniforms i0-i3. */
			MX_R_CMP													= 0xC0,					/**< The condition flags (both). */
			MX_R_CMPX													= 0xC1,					/**< cmp.x. */
			MX_R_CMPY													= 0xC2,					/**< cmp.y. */
			MX_R_PC														= 0xC8,					/**< The program counter. */
		};

		/** Kinds of option operands (MX_DIS_OPERAND::ui64Selector of MX_DOK_OPTION operands). */
		enum MX_OPTION_KINDS : uint8_t {
			MX_OK_DESCRIPTOR,																		/**< An operand descriptor index (shown when the table is not known). */
			MX_OK_CONDITION,																		/**< A condition: bit 3 REFX, bit 2 REFY, bits 1-0 the operator. */
			MX_OK_COMPARE,																			/**< A comparison (0 EQ, 1 NE, 2 LT, 3 LE, 4 GT, 5 GE, 6-7 always true). */
			MX_OK_EMIT,																				/**< SETEMIT flags: bit 0 PRIMEMIT, bit 1 WINDING. */
		};

		/** Condition operators. */
		enum MX_CONDITION_OPS : uint8_t {
			MX_CO_OR,																				/**< cmp.x == REFX || cmp.y == REFY. */
			MX_CO_AND,																				/**< cmp.x == REFX && cmp.y == REFY. */
			MX_CO_X,																				/**< cmp.x == REFX. */
			MX_CO_Y,																				/**< cmp.y == REFY. */
		};

		/** Bits of MX_DIS_OPERAND::ui64Selector of vector operands. */
		enum MX_SELECTOR_BITS : uint32_t {
			MX_SB_KNOWN													= 0x100,				/**< The descriptor is known (bits 7-0 hold the swizzle, or the mask in bits 3-0). */
			MX_SB_IDENTITY												= 0x1B,					/**< The swizzle xyzw. */
		};

		/** Encodings worth naming. */
		enum MX_ENCODINGS : uint32_t {
			MX_E_NOP													= 0x84000000,			/**< NOP. */
			MX_E_END													= 0x88000000,			/**< END. */
		};


		// == Types.
		/** An operation. */
		struct MX_OP {
			uint8_t														ui8Mnemonic = MX_M_INVALID;	/**< MX_MNEMONICS. */
			uint8_t														ui8Form = MX_F_NONE;		/**< MX_FORMS. */
		};

		/** The fields of an operand descriptor. */
		struct MX_DESCRIPTOR {
			uint8_t														ui8Mask = 0xF;			/**< The destination mask (bit 3: x, bit 2: y, bit 1: z, bit 0: w). */
			uint8_t														ui8Swizzle[3] = { MX_SB_IDENTITY, MX_SB_IDENTITY, MX_SB_IDENTITY };	/**< The swizzles of src1-src3 (bits 7-6: x). */
			bool														bNegate[3] = {};		/**< The negations of src1-src3. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_PICA200.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_PICA200; }

		/**
		 * Decodes one instruction.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context (the address).
		 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
		 * \param _diInstruction Receives the instruction.
		 * \return Returns true if the instruction was decoded without errors.
		 **/
		virtual bool												Decode( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const override;

		/**
		 * Determines whether bytes are padding (NOP).
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \param _dcContext The context.
		 * \param _ui32Align The alignment being filled.
		 * \return Returns the number of bytes of padding, or 0.
		 **/
		virtual size_t												IsFiller( const uint8_t * _pui8Bytes, size_t _sSize, const MX_DIS_CONTEXT &_dcContext, uint32_t _ui32Align ) const override;

		/**
		 * Sets the data of the program (the operand descriptors), or nullptr.  The data must outlive the decoder or be replaced.
		 *
		 * \param _pdddData The data.
		 **/
		void														SetData( const MX_DIS_DECODER_DATA * _pdddData ) { m_pdddData = _pdddData; }

		/**
		 * Gets the data of the program.
		 *
		 * \return Returns the data, or nullptr.
		 **/
		const MX_DIS_DECODER_DATA *									Data() const { return m_pdddData; }

		/**
		 * Gets the operation of a word.
		 *
		 * \param _ui32Word The word.
		 * \return Returns the operation (MX_M_INVALID if there is none).
		 **/
		static MX_OP												Op( uint32_t _ui32Word );

		/**
		 * Splits an operand descriptor into its fields.
		 *
		 * \param _ui32Descriptor The descriptor.
		 * \return Returns the fields.
		 **/
		static MX_DESCRIPTOR										SplitDescriptor( uint32_t _ui32Descriptor );

		/**
		 * Makes an operand descriptor from its fields.
		 *
		 * \param _dDescriptor The fields.
		 * \return Returns the descriptor.
		 **/
		static uint32_t												JoinDescriptor( const MX_DESCRIPTOR &_dDescriptor );

		/**
		 * Gets the bits of a descriptor an operation uses (the mask and the swizzles and negations of its sources).
		 *
		 * \param _ui8Form The MX_FORMS value.
		 * \return Returns the bits.
		 **/
		static uint32_t												DescriptorBits( uint8_t _ui8Form );

		/**
		 * Gets the components of a source an operation reads.
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \param _ui32Source The source (0-2).
		 * \param _ui8Mask The destination mask (bit 3: x).
		 * \return Returns the components (bit 3: x, bit 2: y, bit 1: z, bit 0: w).
		 **/
		static uint8_t												SourceComponents( uint8_t _ui8Mnemonic, uint32_t _ui32Source, uint8_t _ui8Mask );

		/**
		 * Gets the bits of a descriptor that change what an operation does (the mask, and the negations and the swizzle components
		 *	of the sources that are read).
		 *
		 * \param _ui8Mnemonic The MX_MNEMONICS value.
		 * \param _ui8Mask The destination mask (bit 3: x).
		 * \return Returns the bits.
		 **/
		static uint32_t												UsedBits( uint8_t _ui8Mnemonic, uint8_t _ui8Mask );

		/**
		 * Gets the number of operand-descriptor index bits of a form (7, 5 for MAD and MADI, or 0).
		 *
		 * \param _ui8Form The MX_FORMS value.
		 * \return Returns the number of bits.
		 **/
		static uint32_t												DescriptorIndexBits( uint8_t _ui8Form );

		/**
		 * Gets a register.
		 *
		 * \param _ui32Id The MX_REGISTERS ID.
		 * \return Returns the register.
		 **/
		static MX_DIS_REGISTER										Register( uint32_t _ui32Id );

		/**
		 * Gets the ID of a destination field.
		 *
		 * \param _ui32Field The 5-bit field.
		 * \return Returns the ID (an output or a temporary).
		 **/
		static uint32_t												DestinationId( uint32_t _ui32Field ) { return _ui32Field < 0x10 ? (MX_R_O0 + _ui32Field) : (_ui32Field & 0x1F); }


	protected :
		// == Members.
		/** The program's data (operand descriptors), or nullptr. */
		const MX_DIS_DECODER_DATA *									m_pdddData = nullptr;
		/** Operations by opcode (bits 31-26). */
		static const MX_OP											m_oOps[64];


		// == Functions.
		/**
		 * Adds a source operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Field The register field.
		 * \param _ui32Index The relative-addressing field (0 for none).
		 * \param _bKnown True if the descriptor is known.
		 * \param _ui8Swizzle The swizzle.
		 * \param _bNegate The negation.
		 **/
		static void													AddSource( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Field, uint32_t _ui32Index, bool _bKnown, uint8_t _ui8Swizzle, bool _bNegate );

		/**
		 * Adds a destination operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Id The register ID.
		 * \param _bKnown True if the descriptor is known.
		 * \param _ui8Mask The mask.
		 **/
		static void													AddDestination( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Id, bool _bKnown, uint8_t _ui8Mask );

		/**
		 * Adds a register operand that is read.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Id The register ID.
		 * \param _bNegate True for an inverted test (JMPU !b0).
		 **/
		static void													AddUniform( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Id, bool _bNegate );

		/**
		 * Adds an option operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui8Kind The MX_OPTION_KINDS.
		 * \param _ui64Value The value.
		 **/
		static void													AddOption( MX_DIS_INSTRUCTION &_diInstruction, uint8_t _ui8Kind, uint64_t _ui64Value );

		/**
		 * Adds a code-address operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Word The instruction index.
		 * \param _bTarget True to record it as a destination.
		 * \param _bCall True for a call destination.
		 **/
		static void													AddAddress( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Word, bool _bTarget, bool _bCall );

		/**
		 * Adds an immediate operand.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui64Value The value.
		 * \param _ui32Bits The size of the field, in bits.
		 **/
		static void													AddImmediate( MX_DIS_INSTRUCTION &_diInstruction, uint64_t _ui64Value, uint32_t _ui32Bits );

		/**
		 * Adds a condition operand and the flags it reads.
		 *
		 * \param _diInstruction The instruction.
		 * \param _ui32Word The word.
		 **/
		static void													AddCondition( MX_DIS_INSTRUCTION &_diInstruction, uint32_t _ui32Word );
	};

}	// namespace mx
