#pragma once

#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeObject.h"
#include "MXPeSignatures.h"
#include "MXPeSignatureTrust.h"

#include <atomic>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace mx {

	/**
	 * Class CPeSignatureChart
	 * \brief Draws certificate-chain cards (root at the top, the signer at the bottom) or a validity timeline that compares a timestamp with
	 *	certificate validity periods.
	 **/
	class CPeSignatureChart : public CPeControl {
	public :
		CPeSignatureChart( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Types.
		/** A chain card. */
		struct MX_CARD {
			CSecureWString												swsRole;									/**< The role (for example "Root CA"). */
			CSecureWString												swsName;									/**< The subject's common name. */
			CSecureWString												swsDetails;									/**< The issuer and validity. */
			CSecureWString												swsBadge;									/**< The badge text (source or trust). */
			COLORREF													crBadge = CLR_INVALID;						/**< The badge color (CLR_INVALID for the subtle color). */
			COLORREF													crStripe = CLR_INVALID;						/**< The color of the card's left stripe. */
		};

		/** A period on the timeline. */
		struct MX_SPAN {
			CSecureWString												swsLabel;									/**< The label. */
			int64_t														i64Start = 0;								/**< The start (seconds since 1970). */
			int64_t														i64End = 0;									/**< The end. */
			COLORREF													crColor = 0;								/**< The color. */
		};

		/** A moment on the timeline. */
		struct MX_MARK {
			CSecureWString												swsLabel;									/**< The label. */
			int64_t														i64Time = 0;								/**< The time. */
			COLORREF													crColor = 0;								/**< The color. */
		};


		// == Functions.
		/**
		 * Shows chain cards.
		 *
		 * \param _vCards The cards, root first.
		 * \param _sSelected The selected card.
		 **/
		void															SetChain( const std::vector<MX_CARD> &_vCards, size_t _sSelected );

		/**
		 * Shows a timeline.
		 *
		 * \param _vSpans The periods.
		 * \param _vMarks The moments.
		 * \param _swsMessage Shown when there is nothing to draw.
		 **/
		void															SetTimeline( const std::vector<MX_SPAN> &_vSpans, const std::vector<MX_MARK> &_vMarks, const CSecureWString &_swsMessage );

		/**
		 * Gets the height needed to draw everything.
		 *
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight() const;

		/**
		 * Sets the function called when a card is clicked.
		 *
		 * \param _fFunc The function (the index of the card).
		 **/
		void															SetOnSelect( const std::function<void ( size_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Members.
		/** True for the timeline, false for chain cards. */
		bool															m_bTimeline = false;
		/** The cards. */
		std::vector<MX_CARD>											m_vCards;
		/** The selected card. */
		size_t															m_sSelected = SIZE_MAX;
		/** The periods. */
		std::vector<MX_SPAN>											m_vSpans;
		/** The moments. */
		std::vector<MX_MARK>											m_vMarks;
		/** The message shown when there is nothing to draw. */
		CSecureWString													m_swsMessage;
		/** The function called when a card is clicked. */
		std::function<void ( size_t )>									m_fOnSelect;


		// == Functions.
		/**
		 * Gets the rectangle of a card.
		 *
		 * \param _sIdx The card.
		 * \param _iWidth The width of the control.
		 * \return Returns the rectangle.
		 **/
		LSW_RECT														CardRect( size_t _sIdx, int _iWidth ) const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Draws the timeline.
		 *
		 * \param _hDc The device context.
		 * \param _rClient The client rectangle.
		 **/
		void															DrawTimeline( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;
	};

	/**
	 * Class CPeSignatureBytes
	 * \brief A scrolling hex view of certificate-table bytes, colored by structure.
	 **/
	class CPeSignatureBytes : public CPeControl {
	public :
		CPeSignatureBytes( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Functions.
		/**
		 * Sets the bytes.
		 *
		 * \param _ui64Base The file offset of the first byte.
		 * \param _vBytes The bytes.
		 * \param _vKinds One CPeSignatures::MX_BYTE_KIND per byte.
		 * \param _swsMessage Shown when there are no bytes.
		 **/
		void															SetData( uint64_t _ui64Base, const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vKinds, const CSecureWString &_swsMessage );

		/**
		 * Highlights a range.
		 *
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The size.
		 * \param _bScroll If true, the range is scrolled into view.
		 **/
		void															SetHighlight( uint64_t _ui64Offset, uint64_t _ui64Size, bool _bScroll );

		/**
		 * Gets the file offset of the first byte.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														Base() const { return m_ui64Base; }

		/**
		 * Gets the number of bytes.
		 *
		 * \return Returns the size.
		 **/
		size_t															Size() const { return m_vBytes.size(); }

		/**
		 * Gets the color of a byte category.
		 *
		 * \param _ui8Kind The category (CPeSignatures::MX_BYTE_KIND).
		 * \return Returns the color.
		 **/
		static COLORREF													KindColor( uint8_t _ui8Kind );

		/**
		 * Sets the function called when a byte is clicked.
		 *
		 * \param _fFunc The function (the file offset).
		 **/
		void															SetOnSelect( const std::function<void ( uint64_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Members.
		/** The file offset of the first byte. */
		uint64_t														m_ui64Base = 0;
		/** The bytes. */
		std::vector<uint8_t>											m_vBytes;
		/** The categories. */
		std::vector<uint8_t>											m_vKinds;
		/** The message. */
		CSecureWString													m_swsMessage;
		/** The highlighted range (file offsets). */
		uint64_t														m_ui64HighStart = 0;
		/** The size of the highlighted range. */
		uint64_t														m_ui64HighSize = 0;
		/** The function called when a byte is clicked. */
		std::function<void ( uint64_t )>								m_fOnSelect;


		// == Functions.
		/**
		 * Gets the height of a row.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														RowHeight();

		/**
		 * Gets the number of bytes per row for a width.
		 *
		 * \param _hDc The device context.
		 * \param _iWidth The width.
		 * \param _iLabelW Receives the width of the offset column.
		 * \param _iCell Receives the width of a byte.
		 * \return Returns 16 or 8.
		 **/
		uint32_t														PerRow( HDC _hDc, int _iWidth, int &_iLabelW, int &_iCell ) const;

		/**
		 * Updates the scrollable height.
		 **/
		void															UpdateHeight();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;
	};

	/**
	 * Class CPeSignaturesPage
	 * \brief The Digital Signatures page: the attribute certificate table, Authenticode signatures (nested signatures and additional signers),
	 *	certificate chains, timestamps, verification against several policies, hash coverage, catalogs, raw bytes, and the ASN.1 structure.
	 *	Verification and catalog searches run on a worker thread.
	 **/
	class CPeSignaturesPage : public CPeControl {
	public :
		CPeSignaturesPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeSignaturesPage();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_RANGE_IN_HEX,											/**< Select bytes in Deus Hex Machina (file offset, size). */
			MX_A_STRUCTURE,												/**< Show a file offset on the PE Structure page. */
		};

		/** Status filters. */
		enum MX_STATUS_FILTER : uint32_t {
			MX_SF_ALL,
			MX_SF_NOT_CHECKED,
			MX_SF_PASSED,
			MX_SF_WARNING,
			MX_SF_FAILED,
			MX_SF_INTEGRITY,
		};

		/** The tabs of the inspector. */
		enum MX_INSPECTOR_TAB : size_t {
			MX_IT_DETAILS,
			MX_IT_CHAIN,
			MX_IT_TIMESTAMP,
			MX_IT_VERIFICATION,
			MX_IT_COVERAGE,
			MX_IT_CATALOGS,
			MX_IT_RAW,
			MX_IT_ASN1,
			MX_IT_VALIDATION,
		};

		/** Raw-byte scopes. */
		enum MX_RAW_SCOPE : uint32_t {
			MX_RS_ALL,
			MX_RS_HEADER,
			MX_RS_PAYLOAD,
		};

		/** Background jobs. */
		enum MX_JOB_KIND : uint32_t {
			MX_JK_VERIFY,
			MX_JK_SEARCH_CATALOGS,
			MX_JK_OPEN_CATALOG,
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_TABLE_IN_HEX											= 900,
			MX_CI_FILTER,
			MX_CI_STATUS,
			MX_CI_VERIFY_ALL,
			MX_CI_LIST,
			MX_CI_ENTRY_IN_HEX,
			MX_CI_EXTRACT,
			MX_CI_VERIFY_SELECTED,
			MX_CI_SIGNATURE,
			MX_CI_TABS,
			MX_CI_LAYOUT,
			MX_CI_LEFT_GRID,
			MX_CI_RIGHT_GRID,
			MX_CI_EXTRA_GRID,
			MX_CI_CHAIN_KIND,
			MX_CI_EXPORT_CERT,
			MX_CI_CHAIN,
			MX_CI_CERT_GRID,
			MX_CI_TS_GRID,
			MX_CI_TIMELINE,
			MX_CI_VIEW_TS_CHAIN,
			MX_CI_POLICY,
			MX_CI_REVOCATION,
			MX_CI_VERIFY_SELECTED_2,
			MX_CI_VERIFY_ALL_2,
			MX_CI_CLEAR_RESULTS,
			MX_CI_RESULTS,
			MX_CI_RESULT_GRID,
			MX_CI_COVERAGE,
			MX_CI_REGIONS,
			MX_CI_REGION_IN_HEX,
			MX_CI_DIGEST_GRID,
			MX_CI_CATALOG_GRID,
			MX_CI_SEARCH_CATALOGS,
			MX_CI_OPEN_CATALOG,
			MX_CI_CATALOGS,
			MX_CI_SCOPE,
			MX_CI_BYTES,
			MX_CI_BYTES_IN_HEX,
			MX_CI_TREE,
			MX_CI_NODE_IN_HEX,
			MX_CI_NODE_GRID,
			MX_CI_ISSUES,
			MX_CI_ISSUE_IN_HEX,
			MX_CI_ISSUE_GRID,
		};

		/** The ID of the job timer. */
		static constexpr UINT_PTR										MX_JOB_TIMER = 0x5161;
		/** The most ASN.1 rows shown. */
		static constexpr size_t											MX_MAX_TREE_ROWS = 20000;
		/** The most raw bytes shown. */
		static constexpr size_t											MX_MAX_RAW = 4 * 1024 * 1024;


		// == Functions.
		/**
		 * Sets the PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was prepared.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Gets the signatures.
		 *
		 * \return Returns the parsed certificate table.
		 **/
		const CPeSignatures &											Signatures() const { return m_psSigs; }

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns a description of the selection or the running job.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Gets the page as text.
		 *
		 * \return Returns the summary, the entries, and the signatures.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, file offset, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called after the selection changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }


	protected :
		// == Types.
		/** A catalog shown on the Catalogs tab. */
		struct MX_CATALOG_ROW {
			bool														bInstalled = false;							/**< True if found by searching the installed catalogs. */
			std::wstring												wsCatalog;									/**< The catalog file. */
			bool														bParsed = false;							/**< True if the catalog was decoded. */
			size_t														sMembers = 0;								/**< The number of members. */
			bool														bMember = false;							/**< True if the catalog lists the file. */
			std::wstring												wsTag;										/**< The member identifier. */
			uint32_t													ui32Alg = CAsn1::MX_OID_UNKNOWN;			/**< The member digest algorithm. */
			std::vector<uint8_t>										vDigest;									/**< The member digest. */
			std::vector<uint8_t>										vFileDigest;								/**< The digest calculated for the file. */
			std::wstring												wsMemberFile;								/**< The member's "File" name. */
			std::wstring												wsOsAttr;									/**< The member's "OSAttr" value. */
			std::wstring												wsSigner;									/**< The catalog signer. */
			uint8_t														ui8Signature = CPeSignatures::MX_ST_NOT_CHECKED;	/**< The status of the catalog's signature. */
			std::wstring												wsSignature;								/**< The catalog signature summary. */
			uint8_t														ui8Windows = CPeSignatures::MX_S_NOT_CHECKED;	/**< The Windows membership result. */
			std::wstring												wsWindows;									/**< The Windows membership result as text. */
			std::wstring												wsError;									/**< Why the catalog could not be used. */
		};

		/** A background job. */
		struct MX_JOB {
			std::atomic<bool>											abCancel { false };							/**< Set to stop the job. */
			std::atomic<bool>											abDone { false };							/**< Set by the worker when it finishes. */
			std::atomic<size_t>											asProgress { 0 };							/**< The items finished. */
			size_t														sTotal = 0;									/**< The number of items. */
			uint32_t													ui32Kind = MX_JK_VERIFY;					/**< The kind (MX_JOB_KIND). */
			CPeSignatures::MX_SETTINGS									sSettings;									/**< The settings used. */
			std::vector<size_t>											vSignatures;								/**< The signatures to verify. */
			std::vector<std::pair<size_t, CPeSignatures::MX_RESULTS>>	vResults;									/**< The verification results. */
			std::wstring												wsCatalog;									/**< The catalog to open. */
			std::vector<MX_CATALOG_ROW>									vCatalogs;									/**< The catalogs found or opened. */
			std::wstring												wsError;									/**< An error. */
		};

		/** A label drawn by the page. */
		struct MX_LABEL {
			int															iX = 0;										/**< The left (content coordinates). */
			int															iY = 0;										/**< The top. */
			int															iW = 0;										/**< The width. */
			int															iH = 0;										/**< The height. */
			CSecureWString												swsText;									/**< The text. */
			COLORREF													crColor = CLR_INVALID;						/**< The color (CLR_INVALID for the subtle color). */
			bool														bWrap = false;								/**< True to wrap. */
			MX_FONTS													fFont = MX_F_SMALL;							/**< The font. */
			bool														bSwatch = false;							/**< True to draw a color swatch instead of text. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The parsed certificate table. */
		CPeSignatures													m_psSigs;
		/** The verification settings. */
		CPeSignatures::MX_SETTINGS										m_sSettings;
		/** The entries that pass the filters. */
		std::vector<size_t>												m_vFiltered;
		/** The selected entry. */
		size_t															m_sSelEntry = SIZE_MAX;
		/** The selected signature. */
		size_t															m_sSelSignature = SIZE_MAX;
		/** The signatures listed in the Signature drop-down. */
		std::vector<size_t>												m_vComboSigs;
		/** The filter text (lowercase). */
		std::wstring													m_wsFilter;
		/** The status filter (MX_STATUS_FILTER). */
		uint32_t														m_ui32Status = MX_SF_ALL;
		/** True to show the timestamp chain on the Certificate Chain tab. */
		bool															m_bTimestampChain = false;
		/** The selected certificate (index into the shown chain). */
		size_t															m_sSelCert = SIZE_MAX;
		/** The raw-byte scope (MX_RAW_SCOPE). */
		uint32_t														m_ui32RawScope = MX_RS_ALL;
		/** The selected byte (file offset) on the Raw Bytes tab. */
		uint64_t														m_ui64SelByte = UINT64_MAX;
		/** The selected coverage region. */
		size_t															m_sSelRegion = SIZE_MAX;
		/** The selected verification check. */
		size_t															m_sSelCheck = 0;
		/** The selected ASN.1 node. */
		uint32_t														m_ui32SelNode = CAsn1::MX_NONE;
		/** The expanded ASN.1 nodes of the selected entry. */
		std::set<uint32_t>												m_sExpanded;
		/** The entry whose ASN.1 tree is shown. */
		size_t															m_sTreeEntry = SIZE_MAX;
		/** The nodes shown in the ASN.1 tree. */
		std::vector<uint32_t>											m_vTreeRows;
		/** The issues shown on the Validation tab. */
		std::vector<CPeSignatures::MX_ISSUE>							m_vIssues;
		/** The selected issue. */
		size_t															m_sSelIssue = SIZE_MAX;
		/** True once the installed catalogs were searched. */
		bool															m_bCatalogsSearched = false;
		/** The catalogs found or opened. */
		std::vector<MX_CATALOG_ROW>										m_vCatalogs;
		/** The selected catalog. */
		size_t															m_sSelCatalog = SIZE_MAX;
		/** An error from the last catalog search. */
		std::wstring													m_wsCatalogError;
		/** The running job. */
		std::shared_ptr<MX_JOB>											m_spJob;
		/** The worker thread. */
		std::thread														m_tThread;
		/** The result of the last action. */
		CSecureWString													m_swsMessage;
		/** True if the last action failed. */
		bool															m_bMessageError = false;
		/** Labels and notes drawn by the page. */
		std::vector<MX_LABEL>											m_vLabels;

		/** Table in Hex. */
		CWidget *														m_pwTableInHex = nullptr;
		/** The filter. */
		CWidget *														m_pwFilter = nullptr;
		/** The status drop-down. */
		CWidget *														m_pwStatus = nullptr;
		/** Verify All (toolbar). */
		CWidget *														m_pwVerifyAll = nullptr;
		/** The entry list. */
		CPeTable *														m_ptList = nullptr;
		/** Entry in Hex, Extract PKCS #7, and Verify Selected. */
		CWidget *														m_pwHeadButtons[3] = {};
		/** The signature drop-down. */
		CWidget *														m_pwSignature = nullptr;
		/** The inspector tabs. */
		CPeTabStrip *													m_ptsTabs = nullptr;
		/** The WIN_CERTIFICATE layout. */
		CPeImageMap *													m_pimLayout = nullptr;
		/** The WIN_CERTIFICATE grid. */
		CPePropertyGrid *												m_ppgLeft = nullptr;
		/** The signer grid. */
		CPePropertyGrid *												m_ppgRight = nullptr;
		/** The details grid. */
		CPePropertyGrid *												m_ppgExtra = nullptr;
		/** The chain drop-down. */
		CWidget *														m_pwChainKind = nullptr;
		/** Export Certificate. */
		CWidget *														m_pwExportCert = nullptr;
		/** The chain cards. */
		CPeSignatureChart *												m_pscChain = nullptr;
		/** The certificate grid. */
		CPePropertyGrid *												m_ppgCert = nullptr;
		/** The timestamp grid. */
		CPePropertyGrid *												m_ppgTimestamp = nullptr;
		/** The validity timeline. */
		CPeSignatureChart *												m_pscTimeline = nullptr;
		/** View Timestamp Chain. */
		CWidget *														m_pwViewTsChain = nullptr;
		/** The policy drop-down. */
		CWidget *														m_pwPolicy = nullptr;
		/** The revocation drop-down. */
		CWidget *														m_pwRevocation = nullptr;
		/** Verify Selected, Verify All, and Clear Results (Verification tab). */
		CWidget *														m_pwVerifyButtons[3] = {};
		/** The verification results. */
		CPeTable *														m_ptResults = nullptr;
		/** The selected result. */
		CPePropertyGrid *												m_ppgResult = nullptr;
		/** The coverage map. */
		CPeImageMap *													m_pimCoverage = nullptr;
		/** The coverage regions. */
		CPeTable *														m_ptRegions = nullptr;
		/** Region in Hex. */
		CWidget *														m_pwRegionInHex = nullptr;
		/** The digest grid. */
		CPePropertyGrid *												m_ppgDigest = nullptr;
		/** The catalog grid. */
		CPePropertyGrid *												m_ppgCatalog = nullptr;
		/** Search Installed Catalogs. */
		CWidget *														m_pwSearchCatalogs = nullptr;
		/** Open Catalog. */
		CWidget *														m_pwOpenCatalog = nullptr;
		/** The catalog list. */
		CPeTable *														m_ptCatalogs = nullptr;
		/** The scope drop-down. */
		CWidget *														m_pwScope = nullptr;
		/** The raw bytes. */
		CPeSignatureBytes *												m_psbBytes = nullptr;
		/** Selection in Hex (Raw Bytes tab). */
		CWidget *														m_pwBytesInHex = nullptr;
		/** The ASN.1 tree. */
		CPeTable *														m_ptTree = nullptr;
		/** Node in Hex. */
		CWidget *														m_pwNodeInHex = nullptr;
		/** The node grid. */
		CPePropertyGrid *												m_ppgNode = nullptr;
		/** The issue list. */
		CPeTable *														m_ptIssues = nullptr;
		/** Issue in Hex. */
		CWidget *														m_pwIssueInHex = nullptr;
		/** The selected issue. */
		CPePropertyGrid *												m_ppgIssue = nullptr;

		/** The toolbar card. */
		LSW_RECT														m_rToolbarCard = {};
		/** The list card. */
		LSW_RECT														m_rListCard = {};
		/** The inspector card. */
		LSW_RECT														m_rInspectorCard = {};
		/** The top of the list footer. */
		int																m_iListFootY = 0;
		/** The top of the inspector header. */
		int																m_iInspectorHeadY = 0;
		/** The top of the legend on the Raw Bytes tab. */
		int																m_iLegendY = -1;
		/** The height of a native control. */
		int																m_iCtrlH = 0;

		/** The function called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called after the selection changes. */
		std::function<void ()>											m_fOnSelChanged;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Applies the filters and fills the list.
		 **/
		void															ApplyFilter();

		/**
		 * Fills the list from m_vFiltered.
		 **/
		void															FillList();

		/**
		 * Fills the Signature drop-down for the selected entry.
		 **/
		void															FillSignatureCombo();

		/**
		 * Fills the inspector for the selected tab.
		 **/
		void															UpdateInspector();

		/**
		 * Fills the Signature Details tab.
		 **/
		void															UpdateDetails();

		/**
		 * Fills the Certificate Chain tab.
		 **/
		void															UpdateChain();

		/**
		 * Fills the Timestamp tab.
		 **/
		void															UpdateTimestamp();

		/**
		 * Fills the Verification tab.
		 **/
		void															UpdateVerification();

		/**
		 * Fills the Hash Coverage tab.
		 **/
		void															UpdateCoverage();

		/**
		 * Fills the Catalogs tab.
		 **/
		void															UpdateCatalogs();

		/**
		 * Fills the Raw Bytes tab.
		 **/
		void															UpdateRaw();

		/**
		 * Fills the ASN.1 tab.
		 *
		 * \param _bRebuild True to rebuild the rows.
		 **/
		void															UpdateTree( bool _bRebuild );

		/**
		 * Fills the Validation tab.
		 **/
		void															UpdateIssues();

		/**
		 * Enables the buttons.
		 **/
		void															UpdateButtons();

		/**
		 * Starts verifying signatures.
		 *
		 * \param _vSignatures The signatures.
		 **/
		void															StartVerify( const std::vector<size_t> &_vSignatures );

		/**
		 * Starts searching the installed catalogs.
		 **/
		void															StartCatalogSearch();

		/**
		 * Asks for a catalog file and starts checking it.
		 **/
		void															OpenCatalog();

		/**
		 * Starts a job on the worker thread.
		 *
		 * \param _spJob The job.
		 * \return Returns true if the job started.
		 **/
		bool															StartJob( const std::shared_ptr<MX_JOB> &_spJob );

		/**
		 * Runs a job (on the worker thread).
		 *
		 * \param _jJob The job.
		 * \param _psSigs The signatures.
		 * \param _wsPath The PE file.
		 **/
		static void														RunJob( MX_JOB &_jJob, const CPeSignatures &_psSigs, const std::wstring &_wsPath );

		/**
		 * Checks a catalog file (on the worker thread).
		 *
		 * \param _wsCatalog The catalog file.
		 * \param _psSigs The signatures of the PE file.
		 * \param _sSettings The settings.
		 * \param _abCancel Set to stop.
		 * \param _vRows Receives the rows.
		 * \param _pchHit The installed-catalog hit, or nullptr for a catalog the user opened.
		 * \param _wsPath The PE file.
		 **/
		static void														CheckCatalog( const std::wstring &_wsCatalog, const CPeSignatures &_psSigs, const CPeSignatures::MX_SETTINGS &_sSettings,
																			const std::atomic<bool> &_abCancel, std::vector<MX_CATALOG_ROW> &_vRows, const CPeSignatureTrust::MX_CATALOG_HIT * _pchHit,
																			const std::wstring &_wsPath );

		/**
		 * Collects the result of a finished job.
		 **/
		void															FinishJob();

		/**
		 * Stops the running job and waits for the worker.
		 **/
		void															StopJob();

		/**
		 * Called after the verification settings change.
		 **/
		void															SettingsChanged();

		/**
		 * Shows the context menu.
		 *
		 * \param _iX The screen position (-1 for the keyboard).
		 * \param _iY The screen position (-1 for the keyboard).
		 * \return Returns true if the menu was shown.
		 **/
		bool															ShowMenu( INT _iX, INT _iY );

		/**
		 * Exports the selected certificate.
		 **/
		void															ExportCertificate();

		/**
		 * Extracts the PKCS #7 object of the selected entry.
		 **/
		void															ExtractPkcs7();

		/**
		 * Writes a verification report.
		 **/
		void															ExportReport();

		/**
		 * Asks for a file name and writes bytes.
		 *
		 * \param _vFilters Pairs of filter names and patterns.
		 * \param _vExtensions The default extension of each filter.
		 * \param _wsDefault The default file name.
		 * \param _fData Returns the bytes for the chosen filter (0-based).
		 * \return Returns the path written, or an empty string.
		 **/
		std::wstring													SaveFile( const std::vector<std::pair<CSecureWString, CSecureWString>> &_vFilters, const std::vector<CSecureWString> &_vExtensions,
																			const std::wstring &_wsDefault, const std::function<std::vector<uint8_t> ( uint32_t )> &_fData );

		/**
		 * Sets the message shown in the list footer.
		 *
		 * \param _swsText The message.
		 * \param _bError True for an error.
		 **/
		void															SetMessage( const CSecureWString &_swsText, bool _bError );

		/**
		 * Gets the selected signature.
		 *
		 * \return Returns the signature, or nullptr.
		 **/
		const CPeSignatures::MX_SIGNATURE *								SelectedSignature() const;

		/**
		 * Gets the chain shown on the Certificate Chain tab (signer or authority first).
		 *
		 * \return Returns the certificate indices (see CPeSignatures::ChainCert()).
		 **/
		std::vector<size_t>												ShownChain() const;

		/**
		 * Gets the selected certificate.
		 *
		 * \return Returns the certificate, or nullptr.
		 **/
		const CPeSignatures::MX_CERT *									SelectedCertificate() const;

		/**
		 * Gets the publisher's name of a signature.
		 *
		 * \param _sSig The signature.
		 * \return Returns the name, or an empty string.
		 **/
		CSecureWString													Publisher( const CPeSignatures::MX_SIGNATURE &_sSig ) const;

		/**
		 * Gets the overall verification text of all signatures.
		 *
		 * \param _crColor Receives the color.
		 * \return Returns the text.
		 **/
		CSecureWString													OverallText( COLORREF &_crColor ) const;

		/**
		 * Gets the text that the filter searches for an entry.
		 *
		 * \param _sEntry The entry.
		 * \return Returns the text (lowercase).
		 **/
		std::wstring													SearchText( size_t _sEntry ) const;

		/**
		 * Gets the color of a check state.
		 *
		 * \param _ui8State The state (CPeSignatures::MX_STATE).
		 * \return Returns the color.
		 **/
		COLORREF														StateColor( uint8_t _ui8State ) const;

		/**
		 * Gets the color of a status.
		 *
		 * \param _ui8Status The status (CPeSignatures::MX_STATUS).
		 * \return Returns the color.
		 **/
		COLORREF														StatusColor( uint8_t _ui8Status ) const;

		/**
		 * Builds the verification report.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ReportText() const;

		/**
		 * Gets the width of the content.
		 *
		 * \return Returns the width in pixels.
		 **/
		int																ContentWidth() const;

		/**
		 * Measures and optionally draws the summary lines under the title.
		 *
		 * \param _hDc The device context.
		 * \param _bDraw True to draw.
		 * \return Returns the bottom of the summary in content coordinates.
		 **/
		int																SummaryBottom( HDC _hDc, bool _bDraw ) const;

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		static std::wstring												ControlText( const CWidget * _pwControl );

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after the page scrolls.
		 **/
		virtual void													Scrolled() override { Layout(); }

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_COMMAND from a child.
		 **/
		virtual LSW_HANDLED												Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * WM_TIMER.
		 **/
		virtual LSW_HANDLED												Timer( UINT_PTR _uiptrId, TIMERPROC _tpProc ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
