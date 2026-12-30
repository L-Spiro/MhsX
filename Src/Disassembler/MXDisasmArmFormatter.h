#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmArm.h"
#include "MXDisasmFormatterBase.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmArmFormatter
	 * \brief Formats ARM and Thumb instructions in unified assembler language (UAL), close to what GNU objdump writes.
	 *
	 * Description: Operands come from the decoded operands; the raw encoding supplies the details that only change how an instruction
	 *	is written (the S suffix, PSR fields, the user-register mark of LDM and STM, and VFP data types).
	 */
	class CDisasmArmFormatter : public CDisasmFormatterBase {
	public :
		CDisasmArmFormatter();
		virtual ~CDisasmArmFormatter();


		// == Types.
		/** The decoded names. */
		struct MX_NAMES {
			std::vector<CSecureWString>								vMnemonics;			/**< Mnemonics by CDisasmArm::MX_MNEMONICS. */
			std::vector<CSecureWString>								vRegisters;			/**< R0 through PC. */
			std::vector<CSecureWString>								vConditions;		/**< Condition suffixes (EQ through AL). */
			std::vector<CSecureWString>								vShifts;			/**< LSL, LSR, ASR, ROR, RRX. */
			std::vector<CSecureWString>								vStatus;			/**< CPSR, SPSR, APSR_nzcv. */
			std::vector<CSecureWString>								vVfpSystem;			/**< VFP system registers by number. */
			std::vector<CSecureWString>								vTypes;				/**< .f32, .f64, .s32, .u32. */
			CSecureWString											swsS;				/**< The S suffix. */
			CSecureWString											swsFields;			/**< The PSR field letters, from f down to c. */
			CSecureWString											swsIflags;			/**< The CPS interrupt flags (a, i, f). */
			CSecureWString											swsEndian;			/**< LE|BE. */
			CSecureWString											swsCoproc;			/**< The coprocessor prefix (p). */
			CSecureWString											swsCoprocReg;		/**< The coprocessor register prefix (c). */
			CSecureWString											swsVfpS;			/**< The single-precision register prefix (s). */
			CSecureWString											swsVfpD;			/**< The double-precision register prefix (d). */
			CSecureWString											swsVmov32;			/**< The .32 of VMOV between a core register and half of a D register. */
			CSecureWString											swsZero;			/**< The floating-point zero of VCMP (0.0). */
			CSecureWString											swsAdr;				/**< ADR, written for ADD Rd, PC, immediate. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_ARM_A32.
		 **/
		virtual uint32_t											Architecture() const override { return MX_DA_ARM_A32; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for native (UAL) and GNU syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const override { return _ui32Syntax == MX_DSY_NATIVE || _ui32Syntax == MX_DSY_GNU; }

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
		 * \param _ui32Id The CDisasmArm::MX_REGISTERS ID.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \param _bNumeric True to write R13, R14, and R15 instead of SP, LR, and PC.
		 * \return Returns the name.
		 **/
		static std::wstring											RegisterName( uint32_t _ui32Id, uint8_t _ui8Case, bool _bNumeric = false );

		/**
		 * Gets the name of a mnemonic.
		 *
		 * \param _ui32Mnemonic The CDisasmArm::MX_MNEMONICS.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		static std::wstring											MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case );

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

		/**
		 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
		 *
		 * \param _swsNames The names.
		 * \param _vList The list.
		 **/
		static void													AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList );
	};

}	// namespace mx
