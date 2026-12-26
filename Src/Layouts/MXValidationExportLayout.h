#pragma once
#include "../MXMhsX.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

#include <functional>
#include <string>

using namespace lsw;

namespace mx {

	/** The state of the Export Validation Report dialog. */
	struct MX_VALIDATION_EXPORT_STATE {
		uint32_t														ui32Format = 0;								/**< The format (CPeValidation::MX_FORMAT). */
		uint32_t														ui32Include = 0;							/**< What to include (CPeValidationPage::MX_INCLUDE). */
		bool															bSelection = false;							/**< True if results are selected. */
		std::function<std::wstring ( uint32_t, uint32_t )>				fBuild;										/**< Builds the report (format, include). */
		std::function<bool ( HWND, uint32_t, uint32_t )>				fSave;										/**< Asks for a file and saves the report (owner, format, include). */
	};

	/**
	 * Class CValidationExportLayout
	 * \brief The layout of the Export Validation Report dialog.
	 **/
	class CValidationExportLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_VALIDATION_EXPORT_IDS : WORD {
			MX_VEI_NONE,
			MX_VEI_DIALOG											= 7870,
			MX_VEI_GROUP_FORMAT,
			MX_VEI_FORMAT,
			MX_VEI_GROUP_INCLUDE,
			MX_VEI_INCLUDE,
			MX_VEI_PREVIEW_LABEL,
			MX_VEI_PREVIEW,
			MX_VEI_NOTE,
			MX_VEI_COPY,
			MX_VEI_SAVE,
			MX_VEI_CLOSE,
		};


		// == Functions.
		/**
		 * Shows the Export Validation Report dialog.  Makes an in-memory copy of the layouts so it can decode strings.
		 *
		 * \param _pwParent The parent window.
		 * \param _pveExport The state of the dialog.
		 * \return Returns TRUE if a report was saved.
		 **/
		static DWORD													CreateValidationExportDialog( CWidget * _pwParent, MX_VALIDATION_EXPORT_STATE * _pveExport );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT										m_wlDialog[];
	};

}	// namespace mx
