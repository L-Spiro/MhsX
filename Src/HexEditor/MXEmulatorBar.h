#pragma once

#include "../MemHack/MXEmulatedProcess.h"
#include "../MXMhsX.h"
#include "../PE/MXPeControls.h"

#include <functional>
#include <memory>


namespace mx {

	/**
	 * Class CEmulatorBar
	 * \brief The band shown above the hex editor's tabs for emulators.
	 *
	 * For a process that exports the MHS X emulator interface, the band offers to show its emulated memory.  For emulated memory,
	 *	the band shows the emulator's state, selects the region shown (or every region stacked), describes the region, shows where
	 *	the caret is, and switches back to the emulator's own process memory.
	 **/
	class CEmulatorBar : public CPeControl {
	public :
		CEmulatorBar( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CEmulatorBar();


		// == Enumerations.
		/** The actions passed to the window. */
		enum MX_ACTIONS : uint32_t {
			MX_A_VIEW_EMULATED,											/**< Show the emulated memory of the process. */
			MX_A_VIEW_PROCESS,											/**< Show the emulator's own process memory. */
			MX_A_SELECT_VIEW,											/**< Show a region (value) or every region (CProcess::MX_ALL_REGIONS). */
			MX_A_LAYOUT_CHANGED,										/**< The emulator's regions changed. */
			MX_A_SET_RANGE,												/**< Set the range of a region the emulator does not describe (value: first, size: last). */
		};

		/** What the band shows. */
		enum MX_MODES : uint8_t {
			MX_M_HIDDEN,												/**< Nothing (the band is hidden). */
			MX_M_OFFER,													/**< A process that is an emulator. */
			MX_M_EMULATED,												/**< Emulated memory. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_VIEW_EMULATED											= 950,
			MX_CI_REGION,
			MX_CI_REFRESH,
			MX_CI_PROCESS,
			MX_CI_FIRST,
			MX_CI_LAST,
			MX_CI_SET_RANGE,
		};

		/** Timers. */
		enum MX_TIMERS : UINT_PTR {
			MX_REFRESH_TIMER											= 1,
		};


		// == Functions.
		/**
		 * Shows the offer to view a process's emulated memory.
		 *
		 * \param _swsExe The file name of the process's executable.
		 **/
		void															ShowOffer( const CSecureWString &_swsExe );

		/**
		 * Shows the controls for emulated memory.
		 *
		 * \param _pepProcess The process whose emulated memory is in use.
		 * \param _spKeepAlive An object that owns _pepProcess, kept alive while the band shows it, or nullptr if _pepProcess outlives the band.
		 **/
		void															ShowEmulated( CEmulatedProcess * _pepProcess, const std::shared_ptr<void> &_spKeepAlive = nullptr );

		/**
		 * Gets the process shown.
		 *
		 * \return Returns the process, or nullptr if the band does not show emulated memory.
		 **/
		CEmulatedProcess *												Process() const { return m_mMode == MX_M_EMULATED ? m_pepProcess : nullptr; }

		/**
		 * Hides the band.
		 **/
		void															HideBar();

		/**
		 * Gets what the band shows.
		 *
		 * \return Returns the mode.
		 **/
		MX_MODES														Mode() const { return m_mMode; }

		/**
		 * Sets the caret position shown.
		 *
		 * \param _ui64Offset The caret's offset in the view.
		 **/
		void															SetCaret( uint64_t _ui64Offset );

		/**
		 * Gets the height the band needs.
		 *
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight() const;

		/**
		 * Sets the function called to perform an action.
		 *
		 * \param _fFunc The function (action, value, size).
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }


	protected :
		// == Members.
		/** What the band shows. */
		MX_MODES														m_mMode = MX_M_HIDDEN;
		/** The process whose emulated memory is shown. */
		CEmulatedProcess *												m_pepProcess = nullptr;
		/** Keeps the owner of m_pepProcess alive. */
		std::shared_ptr<void>											m_spKeepAlive;
		/** The executable offered in MX_M_OFFER. */
		CSecureWString													m_swsExe;
		/** The caret's description. */
		CSecureWString													m_swsCaret;
		/** The caret's offset. */
		uint64_t														m_ui64Caret = 0;
		/** The layout counter the region list was filled from. */
		uint64_t														m_ui64Layout = UINT64_MAX;
		/** The regions listed by the region list, in order (CProcess::MX_ALL_REGIONS for every region). */
		std::vector<int32_t>											m_vViews;
		/** True while the controls are being filled. */
		bool															m_bUpdating = false;
		/** The left of the information text. */
		int																m_iInfoLeft = 0;
		/** The right of the information text. */
		int																m_iInfoRight = 0;
		/** View Emulated Memory. */
		CWidget *														m_pwViewEmulated = nullptr;
		/** The region list. */
		CWidget *														m_pwRegion = nullptr;
		/** Refresh. */
		CWidget *														m_pwRefresh = nullptr;
		/** Process Memory. */
		CWidget *														m_pwProcess = nullptr;
		/** The first address of a range entered by the user. */
		CWidget *														m_pwFirst = nullptr;
		/** The last address of a range entered by the user. */
		CWidget *														m_pwLast = nullptr;
		/** Set Range. */
		CWidget *														m_pwSetRange = nullptr;
		/** Called to perform an action. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Fills the region list from the session.
		 **/
		void															FillRegions();

		/**
		 * Positions and shows the children for the mode.
		 **/
		void															Layout();

		/**
		 * Gets the name of the emulator's executable.
		 *
		 * \return Returns the file name, or an empty string if no emulated memory is shown.
		 **/
		CSecureWString													ProcessName() const;

		/**
		 * Determines whether the region shown needs a range from the user.
		 *
		 * \return Returns true if a single region without a known range is selected.
		 **/
		bool															NeedsRange() const;

		/**
		 * Gets the description of the region shown (flags and size).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													RegionInfo() const;

		/**
		 * Gets the width of a button that shows its text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

		/**
		 * Parses an address typed by the user (hexadecimal, with an optional $ or 0x).
		 *
		 * \param _pwEdit The edit control.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the text is a valid address.
		 **/
		static bool														ParseAddress( const CWidget * _pwEdit, uint64_t &_ui64Value );

		/**
		 * Starts or stops the refresh timer for the mode.
		 **/
		void															UpdateTimer();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Gets the background color.
		 *
		 * \return Returns the color behind the band.
		 **/
		virtual COLORREF												BackColor() const override { return Colors().crPanel; }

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
	};

}	// namespace mx
