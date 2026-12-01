#pragma once
#include "../MXMhsX.h"
#include "../MemHack/MXMemHack.h"
#include "../Options/MXOptions.h"
#include "../Search/MXSearcher.h"
#include <LSWWin.h>
#include <MainWindow/LSWMainWindow.h>
#include <string>
#include <vector>

using namespace lsw;

namespace mx {

	/**
	 * The New Pointer Search dialog.  Finds pointer-sized values at pointer-aligned addresses that point to allocated memory in the
	 *	target process.
	 **/
	class CNewPointerSearchWindow : public lsw::CMainWindow {
	public :
		CNewPointerSearchWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * The WM_INITDIALOG handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					InitDialog();

		/**
		 * The WM_COMMAND handler.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
		 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
		 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * The WM_CLOSE handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED					Close();

		/**
		 * Translates a child's tooltip text.
		 *
		 * \param _sText The encrypted text.
		 * \return Returns the decrypted text.
		 **/
		virtual std::wstring				TranslateTooltip( const std::string &_sText ) {
			return CStringDecoder::DecodeToWString( _sText.c_str(), _sText.size() );
		}


	protected :
		// == Types.
		/** The values of the dialog that are kept between uses. */
		struct MX_SEARCH_WIN_DATA {
			uint32_t						uiEvalType = CUtilities::MX_ET_EXACT;	/**< The evaluation type. */
			std::wstring					wsLValText;								/**< The text of the left value. */
			std::wstring					wsRValText;								/**< The text of the right value. */
			std::wstring					wsExpText;								/**< The text of the expression. */
			std::vector<std::wstring>		vLValHistory;							/**< The left values used before. */
			std::vector<std::wstring>		vRValHistory;							/**< The right values used before. */
			std::vector<std::wstring>		vExpHistory;							/**< The expressions used before. */
			bool							bInvertResults = false;					/**< Invert the search. */
			bool							bStaticOnly = false;					/**< Find only static pointers. */
			bool							bMisaligned = false;					/**< Include pointers to misaligned addresses. */
		};


		// == Members.
		/** The CMemHack object. */
		CMemHack *							m_pmhMemHack;
		/** Was the expression empty the last time it was typed into? */
		bool								m_bLastTypeExpressionWasEmpty;
		/** The values of the dialog that are kept between uses. */
		static MX_SEARCH_WIN_DATA			m_swdData;


		// == Functions.
		/**
		 * Saves the current dialog values.
		 *
		 * \param _swdData Receives the values.
		 **/
		void								SaveDialogData( MX_SEARCH_WIN_DATA &_swdData );

		/**
		 * Validates the dialog and creates the search parameters.
		 *
		 * \param _wsError Receives the error if the dialog is not valid.
		 * \param _spParmsIfValid Receives the search parameters if the dialog is valid.
		 * \return Returns true if the dialog is valid.
		 **/
		bool								DialogContentsAreValid( CSecureWString &_wsError, CSearcher::MX_SEARCH_PARMS &_spParmsIfValid );

		/**
		 * Verifies the Quick Expression.
		 *
		 * \param _sExpression Receives the expression if it is valid.
		 * \param _wsError Receives the error if it is not valid.
		 * \return Returns true if the expression is valid.
		 **/
		bool								VerifyExpression( CSecureString &_sExpression, CSecureWString &_wsError );

		/**
		 * Reads a target address from a combo box.
		 *
		 * \param _wId The ID of the combo box.
		 * \param _ui64Value Receives the address.
		 * \param _wsError Receives the error if the address cannot be read.
		 * \param _bIncomplete If true, an empty combo box is reported as an incomplete range.
		 * \return Returns true if the address was read.
		 **/
		bool								GetTarget( WORD _wId, uint64_t &_ui64Value, CSecureWString &_wsError, bool _bIncomplete );

		/**
		 * Updates the labels, the enabled controls, the Quick Expression, and the description.
		 **/
		void								UpdateDialog();

		/**
		 * Gets the size of a pointer in the target process.
		 *
		 * \return Returns 4 for a 32-bit process or 8 for a 64-bit process.
		 **/
		uint32_t							PointerSize() const;

		/**
		 * Determines whether an address is allocated, accessible memory in the target process.
		 *
		 * \param _ui64Address The address to check.
		 * \return Returns true if a pointer to the address can be dereferenced.
		 **/
		bool								IsValidTarget( uint64_t _ui64Address ) const;

		/**
		 * Creates the Quick Expression that matches an evaluation type and its values.
		 *
		 * \param _sExpression Receives the expression.
		 * \param _lpEvalType The evaluation type.
		 * \param _ui64Low The target (or the low end of the range).
		 * \param _ui64High The high end of the range.
		 **/
		static void							CreateExpression( CSecureString &_sExpression, LPARAM _lpEvalType, uint64_t _ui64Low, uint64_t _ui64High );

		/**
		 * Appends an address to a string as a hexadecimal number the expression evaluator reads (with a 0x prefix).
		 *
		 * \param _sString The string to which to append the address.
		 * \param _ui64Value The address.
		 **/
		static void							AppendHex( CSecureString &_sString, uint64_t _ui64Value );

		/**
		 * The user-variable (??) handler used when verifying expressions.
		 *
		 * \param _uiptrData A pointer to the result to return.
		 * \param _peecContainer The expression container.
		 * \param _rResult Receives the value of ??.
		 * \return Returns true.
		 **/
		static bool __stdcall 				UserVarHandler( uintptr_t _uiptrData, ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult );
	};

}	// namespace mx
