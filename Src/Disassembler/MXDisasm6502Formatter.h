#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasm6502.h"
#include "MXDisasmFormatterBase.h"


namespace mx {

	/**
	 * Class CDisasm6502Formatter
	 * \brief Writes 6502-family instructions in MOS syntax (the syntax of ca65, ASM6, NESASM, and most 6502 assemblers).
	 *
	 * Addresses are written as symbols when a CDisasmSymbols is given and MX_DFO_SYMBOLS is set.  With MX_DFO_ADDRESS_SIZE_MARKS,
	 *	absolute operands that would fit in the zero page are marked (a:$0010) so that the text assembles back to the same bytes.
	 **/
	class CDisasm6502Formatter : public CDisasmFormatterBase {
	public :
		CDisasm6502Formatter( uint32_t _ui32Architecture = MX_DA_2A03 );
		virtual ~CDisasm6502Formatter();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_6502 or MX_DA_2A03.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The syntax (MX_DIS_SYNTAX).
		 * \return Returns true for MX_DSY_NATIVE and MX_DSY_MOS.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_MOS; }

		/**
		 * Formats an instruction.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text, dump, and tokens.
		 * \return Returns true if the instruction was formatted.
		 **/
		virtual bool												Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const override;

		/**
		 * Gets the name of a mnemonic.
		 *
		 * \param _ui32Mnemonic The CDisasm6502::MX_MNEMONICS value.
		 * \param _ui8Case The case (MX_DIS_CASE).
		 * \return Returns the name, or an empty string for an invalid mnemonic.
		 **/
		std::wstring												MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) const;

		/**
		 * Gets the name of a register.
		 *
		 * \param _ui32Register The CDisasm6502::MX_REGISTERS value.
		 * \param _ui8Case The case (MX_DIS_CASE).
		 * \return Returns the name, or an empty string for an invalid register.
		 **/
		static std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case );

		/**
		 * Gets the options that give the conventional 6502 look ($1F, #$1F, %00011111, uppercase mnemonics).
		 *
		 * \return Returns the options.
		 **/
		static MX_DIS_FORMAT_OPTIONS								DefaultOptions();

		/**
		 * Appends an address: a symbol when one is known, otherwise a number.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Bits The size of the number when no symbol is used (8 or 16).
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText The text to which to append.
		 * \param _ui8Highlight The highlight of the token.
		 * \param _ui8Operand The operand.
		 **/
		static void													AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand );


	protected :
		// == Members.
		/** The instruction set. */
		uint32_t													m_ui32Architecture;
		/** The names of the mnemonics, 3 characters each, in the order of CDisasm6502::MX_MNEMONICS. */
		CSecureWString												m_swsNames;
	};

}	// namespace mx
