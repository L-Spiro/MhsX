#pragma once
#include "../MXMhsX.h"
#include "../PE/MXPeEntropy.h"

#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

using namespace lsw;

namespace mx {

	/**
	 * Class CEntropyExportLayout
	 * \brief The layout of the Export Entropy Analysis dialog.
	 **/
	class CEntropyExportLayout {
	public :
		// == Enumerations.
		/** Control IDs. */
		enum MX_ENTROPY_EXPORT_IDS : WORD {
			MX_EEI_NONE,
			MX_EEI_DIALOG											= 7850,
			MX_EEI_GROUP_FORMAT,
			MX_EEI_FORMAT,
			MX_EEI_GROUP_INCLUDE,
			MX_EEI_INC_SUMMARY,
			MX_EEI_INC_PARAMETERS,
			MX_EEI_INC_WINDOWS,
			MX_EEI_INC_REGIONS,
			MX_EEI_INC_HIGH,
			MX_EEI_INC_LOW,
			MX_EEI_INC_HISTOGRAMS,
			MX_EEI_GROUP_RANGE,
			MX_EEI_RANGE,
			MX_EEI_NOTE,
			MX_EEI_OK,
			MX_EEI_CANCEL,
		};


		// == Functions.
		/**
		 * Shows the Export Entropy Analysis dialog.  Makes an in-memory copy of the layouts so it can decode strings.
		 *
		 * \param _pwParent The parent window.
		 * \param _peExport The options to edit; changed only if the user clicks OK.
		 * \return Returns TRUE if the user clicked OK.
		 **/
		static DWORD													CreateEntropyExportDialog( CWidget * _pwParent, CPeEntropy::MX_EXPORT * _peExport );


	protected :
		// == Members.
		/** The layout of the dialog. */
		static LSW_WIDGET_LAYOUT										m_wlDialog[];
	};

}	// namespace mx
