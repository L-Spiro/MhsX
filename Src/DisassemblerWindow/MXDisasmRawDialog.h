#pragma once

#include "../Disassembler/MXDisasmRawSource.h"
#include "../Layouts/MXDisasmRawLayout.h"
#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CDisasmRawDialog
	 * \brief The Open Raw Binary dialog: chooses the instruction set of a file that is neither an executable nor a ROM, and where its
	 *	bytes go.
	 **/
	class CDisasmRawDialog : public lsw::CMainWindow {
	public :
		CDisasmRawDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Types.
		/** What the dialog edits. */
		struct MX_DATA {
			CDisasmRawSource::MX_OPTIONS *									poOptions = nullptr;									/**< The options (changed only if the user clicks OK). */
			uint64_t														ui64FileSize = 0;										/**< The size of the file. */
			CSecureWString													swsName;												/**< The name of the file. */
		};


		// == Functions.
		/**
		 * Shows the dialog.
		 *
		 * \param _pwParent The parent window.
		 * \param _swsName The name of the file.
		 * \param _ui64FileSize The size of the file.
		 * \param _oOptions The options to edit; changed only if the user clicks OK.
		 * \return Returns true if the user clicked OK.
		 **/
		static bool															Show( CWidget * _pwParent, const CSecureWString &_swsName, uint64_t _ui64FileSize, CDisasmRawSource::MX_OPTIONS &_oOptions );

		/**
		 * Suggests options for a file: a DOS .COM file at 100h in 16-bit code, a file of 64 KiB or less as 6502 code ending at FFFFh (so
		 *	that its vectors are where the CPU reads them), and anything else as x86-64 code at 0.
		 *
		 * \param _swsName The name of the file.
		 * \param _ui64FileSize The size of the file.
		 * \param _oOptions Receives the options.
		 **/
		static void															Suggest( const CSecureWString &_swsName, uint64_t _ui64FileSize, CDisasmRawSource::MX_OPTIONS &_oOptions );

		/**
		 * Parses a hexadecimal number (an optional 0x, $, or h, and spaces, are allowed).
		 *
		 * \param _wsText The text.
		 * \param _ui64Value Receives the value.
		 * \return Returns false if the text is not a hexadecimal number that fits in 64 bits.
		 **/
		static bool															ParseHex( const std::wstring &_wsText, uint64_t &_ui64Value );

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
		 * \param _wId The control or command.
		 * \param _pwSrc The source control.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * Handles WM_COMMAND from a menu or accelerator.
		 *
		 * \param _wId The command.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED													MenuCommand( WORD _wId ) override;


	protected :
		// == Members.
		/** What the dialog edits. */
		MX_DATA *															m_pdData = nullptr;


		// == Functions.
		/**
		 * Reads the controls, checks them, and closes the dialog if they are valid.
		 **/
		void																Accept();

		/**
		 * Writes a number into an edit control as hexadecimal.
		 *
		 * \param _wId The control.
		 * \param _ui64Value The value.
		 **/
		void																SetHex( WORD _wId, uint64_t _ui64Value );

		/**
		 * Gets the text of a control.
		 *
		 * \param _wId The control.
		 * \return Returns the text.
		 **/
		std::wstring														Text( WORD _wId );


	private :
		/** The parent class. */
		typedef lsw::CMainWindow											CParent;
	};

}	// namespace mx
