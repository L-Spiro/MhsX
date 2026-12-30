#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmPica200.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPica200Formatter
	 * \brief Formats PICA200 shader instructions in the syntax of the picasso assembler (dp4 o0.x, c0, r0.xyzw).
	 *
	 * Description: Registers named by the shader binary (uniforms, inputs, and outputs) are written by name when the program's
	 *	data is set.  Relative addressing is written as c10[a0.x] (or name[a0.x+2] for named arrays); IFU and IFC show their ELSE
	 *	and end addresses, CALL its instruction count, and LOOP the last instruction of its body.
	 */
	class CDisasmPica200Formatter : public CDisasmFormatterBase {
	public :
		CDisasmPica200Formatter();
		virtual ~CDisasmPica200Formatter();


		// == Types.
		/** The decoded names. */
		struct MX_NAMES {
			std::vector<CSecureWString>								vMnemonics;			/**< Mnemonics by CDisasmPica200::MX_MNEMONICS. */
			std::vector<CSecureWString>								vPrefixes;			/**< The prefixes of v, r, c, o, b, and i registers. */
			std::vector<CSecureWString>								vSpecial;			/**< a0, a0.x, a0.y, aL, cmp, cmp.x, cmp.y, pc. */
			std::vector<CSecureWString>								vCompares;			/**< eq, ne, lt, le, gt, ge. */
			std::vector<CSecureWString>								vEmit;				/**< prim, inv. */
			CSecureWString											swsComponents;		/**< xyzw. */
			CSecureWString											swsAnd;				/**< &&. */
			CSecureWString											swsOr;				/**< ||. */
			CSecureWString											swsDesc;			/**< desc. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_PICA200.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_PICA200; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE; }

		/**
		 * Formats an instruction.
		 *
		 * \param _diInstruction The instruction.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText Receives the text.
		 * \return Returns true if the instruction was formatted.
		 **/
		virtual bool												Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const override;

		/**
		 * Sets the data of the program (register names), or nullptr.  The data must outlive the formatter or be replaced.
		 *
		 * \param _pdddData The data.
		 **/
		void														SetData( const MX_DIS_DECODER_DATA * _pdddData ) { m_pdddData = _pdddData; }

		/**
		 * Gets the default options.
		 *
		 * \return Returns the options.
		 **/
		static MX_DIS_FORMAT_OPTIONS								DefaultOptions();

		/**
		 * Gets the decoded names (decoded once, on first use).
		 *
		 * \return Returns the names.
		 **/
		static const MX_NAMES &										Names();

		/**
		 * Gets the name of a register.
		 *
		 * \param _ui32Id The CDisasmPica200::MX_REGISTERS ID.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name (empty if the ID is not a register).
		 **/
		static std::wstring											RegisterName( uint32_t _ui32Id, uint8_t _ui8Case );

		/**
		 * Gets the name of a mnemonic.
		 *
		 * \param _ui32Mnemonic The CDisasmPica200::MX_MNEMONICS.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		static std::wstring											MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case );

		/**
		 * Gets the shortest text of a swizzle that selects the components an operation reads (picasso repeats the last letter
		 *	written); empty if those components are not moved.
		 *
		 * \param _ui8Swizzle The swizzle (bits 7-6: x).
		 * \param _ui8Used The components that are read (bit 3: x).
		 * \return Returns the text, without the dot.
		 **/
		static std::wstring											SwizzleText( uint8_t _ui8Swizzle, uint8_t _ui8Used );

		/**
		 * Gets the text of a destination mask (empty for xyzw).
		 *
		 * \param _ui8Mask The mask (bit 3: x).
		 * \return Returns the text, without the dot.
		 **/
		static std::wstring											MaskText( uint8_t _ui8Mask );

		/**
		 * Finds the name of a register in the program's data.  Names whose code range holds the address are used; if none does,
		 *	the names without a range are.
		 *
		 * \param _pdddData The data, or nullptr.
		 * \param _ui32Id The register ID.
		 * \param _ui64Address The address of the instruction.
		 * \param _ui32Offset Receives the position of the register in its named run.
		 * \param _bArray Receives true if the run holds more than one register.
		 * \return Returns the alias, or nullptr.
		 **/
		static const MX_DIS_REGISTER_ALIAS *						FindAlias( const MX_DIS_DECODER_DATA * _pdddData, uint32_t _ui32Id, uint64_t _ui64Address, uint32_t &_ui32Offset, bool &_bArray );

		/**
		 * Determines whether a name applies at an address.
		 *
		 * \param _pdddData The data.
		 * \param _draAlias The name.
		 * \param _ui64Address The address of the instruction.
		 * \return Returns true if the name's range holds the address, or if it has no range and no range holds the address.
		 **/
		static bool													AliasApplies( const MX_DIS_DECODER_DATA &_pdddData, const MX_DIS_REGISTER_ALIAS &_draAlias, uint64_t _ui64Address );

		/**
		 * Appends an address, or the symbol at it.
		 *
		 * \param _ui64Address The address.
		 * \param _dfoOptions The options.
		 * \param _pdsSymbols Names of addresses, or nullptr.
		 * \param _dtText The text.
		 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
		 * \param _ui8Operand The operand.
		 **/
		static void													AppendAddress( uint64_t _ui64Address, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand );


	protected :
		// == Members.
		/** The program's data, or nullptr. */
		const MX_DIS_DECODER_DATA *									m_pdddData = nullptr;


		// == Functions.
		/**
		 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
		 *
		 * \param _swsNames The names.
		 * \param _vList The list.
		 **/
		static void													AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList );
	};

}	// namespace mx
