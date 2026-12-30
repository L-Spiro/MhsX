#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmMips.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmMipsFormatter
	 * \brief Formats R5900 (Emotion Engine) and MIPS I (R3000A) instructions in GNU as syntax.
	 *
	 * Description: Registers use their ABI names (or $n), numbers are C-style, and pseudo-instructions (nop, move, li, b, beqz, ...)
	 *	are used when MX_DFO_PSEUDO_INSTRUCTIONS is set.  COP2 macro instructions use the VU formatter's names and operands.
	 */
	class CDisasmMipsFormatter : public CDisasmFormatterBase {
	public :
		CDisasmMipsFormatter( uint32_t _ui32Architecture = MX_DA_R5900 );
		virtual ~CDisasmMipsFormatter();


		// == Types.
		/** The decoded names. */
		struct MX_NAMES {
			std::vector<CSecureWString>								vMnemonics;			/**< Mnemonics by CDisasmMips::MX_MNEMONICS (below MX_M_VU). */
			std::vector<CSecureWString>								vGpr;				/**< ABI names of the general registers. */
			std::vector<CSecureWString>								vCop0Ee;			/**< R5900 COP0 register names. */
			std::vector<CSecureWString>								vCop0R3000;			/**< R3000A COP0 register names. */
			std::vector<CSecureWString>								vDebug;				/**< R5900 debug registers (BPC, IAB, ...). */
			std::vector<CSecureWString>								vPerf;				/**< R5900 performance registers. */
			std::vector<CSecureWString>								vGteData;			/**< GTE data registers. */
			std::vector<CSecureWString>								vGteControl;		/**< GTE control registers. */
			std::vector<CSecureWString>								vCacheOps;			/**< R5900 CACHE operations by code (empty where none). */
			std::vector<CSecureWString>								vGteMx;				/**< MVMVA matrices. */
			std::vector<CSecureWString>								vGteV;				/**< MVMVA vectors. */
			std::vector<CSecureWString>								vGteCv;				/**< MVMVA translation vectors. */
			std::vector<CSecureWString>								vSpecial;			/**< HI, LO, PC, HI1, LO1, SA, ACC. */
			CSecureWString											swsFpr;				/**< The FPR prefix. */
			CSecureWString											swsFcr;				/**< The FPU control-register prefix. */
			CSecureWString											swsInterlock;		/**< The interlock suffix (.i). */
			CSecureWString											swsSf;				/**< The GTE sf flag. */
			CSecureWString											swsLm;				/**< The GTE lm flag. */
		};


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns MX_DA_R5900 or MX_DA_MIPS_I.
		 **/
		virtual uint32_t											Architecture() const override { return m_ui32Architecture; }

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The MX_DIS_SYNTAX.
		 * \return Returns true for the native and GNU syntaxes.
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
		 * \param _ui32Id The CDisasmMips::MX_REGISTERS (or CDisasmPs2Vu::MX_REGISTERS) ID.
		 * \param _ui8Case The MX_DIS_CASE.
		 * \param _bNumeric True for numbers ($4) rather than ABI names (a0).
		 * \param _ui32Architecture The instruction set (COP0 names differ).
		 * \param _i16Lane The selected field of a VU register, or -1.
		 * \return Returns the name.
		 **/
		static std::wstring											RegisterName( uint32_t _ui32Id, uint8_t _ui8Case, bool _bNumeric, uint32_t _ui32Architecture, int16_t _i16Lane = -1 );

		/**
		 * Gets the name of a mnemonic.
		 *
		 * \param _ui32Mnemonic The CDisasmMips::MX_MNEMONICS value (below MX_M_VU).
		 * \param _ui8Case The MX_DIS_CASE.
		 * \return Returns the name.
		 **/
		static std::wstring											MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case );


	protected :
		// == Members.
		/** The instruction set. */
		uint32_t													m_ui32Architecture;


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
