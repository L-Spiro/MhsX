#pragma once
#include "../MXMhsX.h"
#include "../Layouts/MXBookmarkLayout.h"
#include "../Strings/MXStringDecoder.h"

#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace mx {

	/**
	 * The Add/Edit Bookmark dialog (Find -> Add/Edit Bookmark...).  Sets the name, type, array size, color, and byte order of a
	 *	bookmark.  The type and array size decide the size of the bookmark.
	 **/
	class CBookmarkDialog : public lsw::CMainWindow {
	public :
		CBookmarkDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CBookmarkDialog();


		// == Functions.
		/**
		 * Handles WM_INITDIALOG.  Fills in the bookmark.
		 *
		 * \return Returns LSW_H_HANDLED (the focus is set here).
		 **/
		virtual LSW_HANDLED											InitDialog();

		/**
		 * Handles WM_CLOSE.  Closes the dialog as Cancel.
		 *
		 * \return Returns LSW_H_HANDLED.
		 **/
		virtual LSW_HANDLED											Close();

		/**
		 * Handles WM_COMMAND.  Add/Update checks and returns the bookmark; Cancel closes the dialog; changes to the type and array size
		 *	update the size shown.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator; otherwise a control notification code.
		 * \param _wId The identifier for the command or control.
		 * \param _pwSrc The source control for control notifications; otherwise nullptr.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED											Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Handles WM_COMMAND from a menu (Escape).
		 *
		 * \param _wId The menu command identifier.
		 * \return Returns a LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED											MenuCommand( WORD _wId );


	protected :
		// == Members.
		/** The parameters. */
		CBookmarkLayout::MX_BOOKMARK_PARMS *						m_pbpParms;


		// == Functions.
		/**
		 * Gets the selected type.
		 *
		 * \return Returns the type (a CBookmarks::MX_TYPES value).
		 **/
		uint32_t													SelectedType() const;

		/**
		 * Reads the array size.  "(none)" and an empty box mean no array.
		 *
		 * \param _ui32Size Receives the array size (0 for none).
		 * \param _bShowErrors If true, errors are shown in a message box and the control is given the focus.
		 * \return Returns true if the array size is valid.
		 **/
		bool														GetArraySize( uint32_t &_ui32Size, bool _bShowErrors );

		/**
		 * Shows the size of the bookmark given the type and array size.
		 **/
		void														UpdateSize();

		/**
		 * Enables the color buttons if Use Custom Color is checked.
		 **/
		void														UpdateColorControls();

		/**
		 * Determines whether a check box or radio button is checked.
		 *
		 * \param _wId The control.
		 * \return Returns true if it is checked.
		 **/
		bool														Checked( WORD _wId ) const;

		/**
		 * Formats a number as "123 (0x7B)".
		 *
		 * \param _ui64Value The number.
		 * \return Returns the text.
		 **/
		static CSecureWString										NumberText( uint64_t _ui64Value );


	private :
		/** The parent object. */
		typedef lsw::CMainWindow									CParent;
	};

}	// namespace mx
