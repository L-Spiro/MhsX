#pragma once

#include "../Layouts/MXDisasmAssembleLayout.h"
#include "../MXMhsX.h"
#include "MXDisasmPanels.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmAssembleDialog
	 * \brief The Assemble dialog of the Disassembler window: an instruction (or hexadecimal bytes) is typed, the encodings are shown as
	 *	it is typed, and the chosen one replaces the bytes at the address.  The rest of the last instruction replaced can be filled with
	 *	NOPs, and the dialog can stay open to go on to the next instruction.
	 **/
	class CDisasmAssembleDialog : public lsw::CMainWindow {
	public :
		CDisasmAssembleDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Enumerations.
		/** Limits. */
		enum MX_ASSEMBLE_LIMITS : uint32_t {
			MX_AL_HISTORY													= 32,					/**< The most recent lines kept. */
			MX_AL_MAX_BYTES													= 256,					/**< The most bytes typed in Bytes mode. */
		};


		// == Types.
		/** The data given to the dialog. */
		struct MX_DATA {
			CDisasmViewHost *												pdvhHost = nullptr;										/**< The window whose document is changed. */
			std::vector<std::wstring> *										pvHistory = nullptr;									/**< The recent lines (updated). */
			uint64_t														ui64Address = 0;										/**< Where to assemble (receives where the dialog stopped). */
			uint32_t														ui32Changes = 0;										/**< Receives the number of changes made. */
			bool															bBytes = false;											/**< True to type bytes rather than an instruction. */
			bool															bFill = true;											/**< Fill the rest of the last instruction replaced with NOPs (updated). */
			bool															bKeep = false;											/**< Keep the dialog open and go on to the next instruction (updated). */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _dData The data.
		 * \return Returns true if at least one change was made.
		 **/
		static bool															Show( CWidget * _pwParent, MX_DATA &_dData );

		/**
		 * Handles WM_INITDIALOG.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													InitDialog() override;

		/**
		 * Handles WM_CLOSE.
		 *
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Close() override;

		/**
		 * Handles WM_COMMAND.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The command.
		 * \param _pwSrc The control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles IDOK and IDCANCEL.
		 *
		 * \param _wId The command.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MenuCommand( WORD _wId ) override;

		/**
		 * Reads hexadecimal bytes (90 90, EB05, 0x90,0x90).
		 *
		 * \param _wsText The text.
		 * \param _vBytes Receives the bytes.
		 * \return Returns true if the text is only bytes and there is at least one.
		 **/
		static bool															ParseBytes( const std::wstring &_wsText, std::vector<uint8_t> &_vBytes );

		/**
		 * Gets text that explains an assembler error.
		 *
		 * \param _ui32Code The MX_DIS_ASM_ERRORS value.
		 * \return Returns the text.
		 **/
		static CSecureWString												ErrorText( uint32_t _ui32Code );


	protected :
		// == Members.
		/** The data. */
		MX_DATA *															m_pdData = nullptr;
		/** The encodings of what was typed. */
		std::vector<MX_DIS_ASM_MODEL>										m_vModels;
		/** The bytes that would be written (the chosen encoding and the filling NOPs). */
		std::vector<uint8_t>												m_vBytes;
		/** The text of the chosen encoding, for the list of changes. */
		std::wstring														m_wsText;
		/** True if m_vBytes can be written. */
		bool																m_bValid = false;


		// == Functions.
		/**
		 * Shows where the change goes and what is there now.
		 **/
		void																Describe();

		/**
		 * Assembles (or reads the bytes of) what was typed and lists the encodings.
		 *
		 * \param _wsText What was typed.
		 **/
		void																Preview( const std::wstring &_wsText );

		/**
		 * Works out the bytes of the chosen encoding, what they replace, and any warnings.
		 **/
		void																ShowChoice();

		/**
		 * Writes the bytes.
		 **/
		void																Apply();

		/**
		 * Gets the text of the edit box.
		 *
		 * \return Returns the text.
		 **/
		std::wstring														TypedText();

		/**
		 * Sets the text of a control.
		 *
		 * \param _wId The control.
		 * \param _wsText The text.
		 **/
		void																SetControlText( WORD _wId, const std::wstring &_wsText );

		/**
		 * Determines whether a check box or radio button is checked.
		 *
		 * \param _wId The control.
		 * \return Returns true if it is checked.
		 **/
		bool																Checked( WORD _wId );

		/**
		 * Checks or clears a check box or radio button.
		 *
		 * \param _wId The control.
		 * \param _bCheck True to check it.
		 **/
		void																SetChecked( WORD _wId, bool _bCheck );

		/**
		 * Enables or disables a control.
		 *
		 * \param _wId The control.
		 * \param _bEnable True to enable it.
		 **/
		void																EnableControl( WORD _wId, bool _bEnable );

		/**
		 * Formats bytes as hexadecimal pairs separated by spaces.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the text.
		 **/
		static std::wstring													HexBytes( const uint8_t * _pui8Bytes, size_t _sSize );


	private :
		/** The base class. */
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
