#include "MXEmulatorBar.h"

#include "../Emulator/MhsXEmulatorApi.h"
#include "../Layouts/MXLayoutManager.h"
#include "../Strings/MXStringDecoder.h"

#include <Base/LSWBase.h>

#include <algorithm>
#include <filesystem>


namespace mx {

	namespace {

		/**
		 * Formats a number as hexadecimal with at least 4 digits and a leading $.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text.
		 **/
		std::wstring													Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
			std::wstring wsRet;
			do {
				const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
				wsRet.insert( wsRet.begin(), wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) ) );
				_ui64Value >>= 4;
			} while ( _ui64Value );
			while ( wsRet.size() < _ui32Digits ) { wsRet.insert( wsRet.begin(), L'0' ); }
			wsRet.insert( wsRet.begin(), L'$' );
			return wsRet;
		}

		/**
		 * Gets the number of hexadecimal digits needed for a value (at least 4).
		 *
		 * \param _ui64Value The value.
		 * \return Returns the number of digits.
		 **/
		uint32_t														Digits( uint64_t _ui64Value ) {
			uint32_t ui32Digits = 1;
			while ( _ui64Value >>= 4 ) { ++ui32Digits; }
			return std::max( ui32Digits, 4U );
		}

		/**
		 * Formats a decimal number with digit grouping.
		 *
		 * \param _ui64Value The value.
		 * \return Returns the text.
		 **/
		std::wstring													Dec( uint64_t _ui64Value ) {
			std::wstring wsRet = std::to_wstring( _ui64Value );
			for ( size_t I = wsRet.size(); I > 3; I -= 3 ) { wsRet.insert( wsRet.begin() + (I - 3), L',' ); }
			return wsRet;
		}

		/**
		 * Formats a size in bytes.
		 *
		 * \param _ui64Size The size.
		 * \return Returns the size in MiB or KiB when it is a whole number of them, otherwise in bytes.
		 **/
		CSecureWString													SizeText( uint64_t _ui64Size ) {
			CSecureWString swsRet;
			if ( _ui64Size && (_ui64Size % (1024ULL * 1024ULL)) == 0 ) {
				swsRet = Dec( _ui64Size / (1024ULL * 1024ULL) );
				swsRet += _DEC_WS_D5D99EE3__MiB;
			}
			else if ( _ui64Size && (_ui64Size % 1024ULL) == 0 ) {
				swsRet = Dec( _ui64Size / 1024ULL );
				swsRet += _DEC_WS_D154E251__KiB;
			}
			else {
				swsRet = Dec( _ui64Size );
				swsRet += _ui64Size == 1 ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes;
			}
			return swsRet;
		}

		/**
		 * Gets the separator placed between items of a list (a middle dot with spaces).
		 *
		 * \return Returns the separator.
		 **/
		CSecureWString													Dot() {
			CSecureWString swsRet = _DEC_WS_E96CCF45__;
			swsRet.push_back( wchar_t( 0x00B7 ) );
			swsRet += _DEC_WS_E96CCF45__;
			return swsRet;
		}

		/**
		 * Gets the text of a control.
		 *
		 * \param _pwControl The control.
		 * \return Returns the text.
		 **/
		std::wstring													ControlText( const CWidget * _pwControl ) {
			std::wstring wsRet;
			if ( !_pwControl || !_pwControl->Wnd() ) { return wsRet; }
			const int iLen = ::GetWindowTextLengthW( _pwControl->Wnd() );
			if ( iLen <= 0 || iLen > 4096 ) { return wsRet; }
			wsRet.resize( size_t( iLen ) + 1 );
			const int iGot = ::GetWindowTextW( _pwControl->Wnd(), wsRet.data(), iLen + 1 );
			wsRet.resize( size_t( std::clamp( iGot, 0, iLen ) ) );
			return wsRet;
		}

	}	// namespace

	CEmulatorBar::~CEmulatorBar() {
		if ( Wnd() ) { ::KillTimer( Wnd(), MX_REFRESH_TIMER ); }
	}

	// == Functions.
	/**
	 * Shows the offer to view a process's emulated memory.
	 *
	 * \param _swsExe The file name of the process's executable.
	 **/
	void CEmulatorBar::ShowOffer( const CSecureWString &_swsExe ) {
		if ( !m_pwViewEmulated && !CreateChildren() ) { return; }
		m_mMode = MX_M_OFFER;
		m_pepProcess = nullptr;
		m_spKeepAlive.reset();
		m_swsExe = _swsExe;
		UpdateTimer();
		Layout();
	}

	/**
	 * Shows the controls for emulated memory.
	 *
	 * \param _pepProcess The process whose emulated memory is in use.
	 * \param _spKeepAlive An object that owns _pepProcess, kept alive while the band shows it, or nullptr if _pepProcess outlives the band.
	 **/
	void CEmulatorBar::ShowEmulated( CEmulatedProcess * _pepProcess, const std::shared_ptr<void> &_spKeepAlive ) {
		if ( !m_pwViewEmulated && !CreateChildren() ) { return; }
		if ( !_pepProcess || !_pepProcess->IsEmulated() ) {
			HideBar();
			return;
		}
		m_mMode = MX_M_EMULATED;
		if ( m_pepProcess != _pepProcess ) { m_ui64Layout = UINT64_MAX; }
		m_pepProcess = _pepProcess;
		m_spKeepAlive = _spKeepAlive;
		FillRegions();
		SetCaret( m_ui64Caret );
		UpdateTimer();
		Layout();
	}

	/**
	 * Hides the band.
	 **/
	void CEmulatorBar::HideBar() {
		m_mMode = MX_M_HIDDEN;
		m_pepProcess = nullptr;
		m_spKeepAlive.reset();
		UpdateTimer();
	}

	/**
	 * Sets the caret position shown.
	 *
	 * \param _ui64Offset The caret's offset in the view.
	 **/
	void CEmulatorBar::SetCaret( uint64_t _ui64Offset ) {
		m_ui64Caret = _ui64Offset;
		CSecureWString swsCaret;
		if ( m_mMode == MX_M_EMULATED && m_pepProcess && m_pepProcess->Segments().size() ) {
			swsCaret = _DEC_WS_E9F2E6C6_Caret__;
			swsCaret += m_pepProcess->DescribeAddress( _ui64Offset );
		}
		if ( swsCaret != m_swsCaret ) {
			m_swsCaret = swsCaret;
			if ( Wnd() ) { ::InvalidateRect( Wnd(), NULL, FALSE ); }
		}
	}

	/**
	 * Gets the name of the emulator's executable.
	 *
	 * \return Returns the file name, or an empty string if no emulated memory is shown.
	 **/
	CSecureWString CEmulatorBar::ProcessName() const {
		if ( !m_pepProcess ) { return CSecureWString(); }
		try {
			const std::filesystem::path pPath = std::wstring( m_pepProcess->QueryProcessImageName( 0 ) );
			return CSecureWString( pPath.filename().wstring() );
		}
		catch ( ... ) { return CSecureWString(); }
	}

	/**
	 * Gets the height the band needs.
	 *
	 * \return Returns the height in pixels.
	 **/
	int CEmulatorBar::PreferredHeight() const {
		return std::max( Scale( 28 ), FontHeight( MX_F_NORMAL ) + Scale( 12 ) ) + Scale( 10 );
	}

	/**
	 * Creates the children.
	 *
	 * \return Returns true if every child was created.
	 **/
	bool CEmulatorBar::CreateChildren() {
		mx::CLayoutManager * plmLayout = static_cast<mx::CLayoutManager *>(lsw::CBase::LayoutManager());
		if ( !plmLayout ) { return false; }
		auto fNative = [&]( WORD _wType, WORD _wId, DWORD _dwStyle, DWORD _dwStyleEx ) -> CWidget * {
			LSW_WIDGET_LAYOUT wlLayout = {};
			wlLayout.ltType = _wType;
			wlLayout.wId = _wId;
			wlLayout.bEnabled = TRUE;
			wlLayout.dwWidth = 10;
			wlLayout.dwHeight = 10;
			wlLayout.dwStyle = WS_CHILD | WS_TABSTOP | _dwStyle;
			wlLayout.dwStyleEx = _dwStyleEx;
			CWidget * pwRet = plmLayout->CreateWidget( plmLayout->FixLayout( wlLayout ), this, TRUE, NULL, 0 );
			if ( pwRet && pwRet->Wnd() ) { ::SendMessageW( pwRet->Wnd(), WM_SETFONT, reinterpret_cast<WPARAM>(Font( MX_F_NORMAL )), FALSE ); }
			return pwRet;
		};
		auto fButton = [&]( WORD _wId, const CSecureWString &_swsText ) -> CWidget * {
			CWidget * pwRet = fNative( LSW_LT_BUTTON, _wId, BS_PUSHBUTTON, 0 );
			if ( pwRet ) { ::SetWindowTextW( pwRet->Wnd(), _swsText.c_str() ); }
			return pwRet;
		};
		m_pwViewEmulated = fButton( MX_CI_VIEW_EMULATED, _DEC_WS_4CE4116E_View_Emulated_Memory );
		m_pwRegion = fNative( LSW_LT_COMBOBOX, MX_CI_REGION, CBS_DROPDOWNLIST | WS_VSCROLL, 0 );
		m_pwRefresh = fButton( MX_CI_REFRESH, _DEC_WS_AF3C9967_Refresh );
		m_pwProcess = fButton( MX_CI_PROCESS, _DEC_WS_F06977BE_Process_Memory );
		m_pwFirst = fNative( LSW_LT_EDIT, MX_CI_FIRST, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwLast = fNative( LSW_LT_EDIT, MX_CI_LAST, ES_AUTOHSCROLL | ES_LEFT, WS_EX_CLIENTEDGE );
		m_pwSetRange = fButton( MX_CI_SET_RANGE, _DEC_WS_BE32B49C_Set_Range );
		if ( !m_pwViewEmulated || !m_pwRegion || !m_pwRefresh || !m_pwProcess || !m_pwFirst || !m_pwLast || !m_pwSetRange ) { return false; }
		::SendMessageW( m_pwFirst->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_C01440B8_First___0000_ ).c_str()) );
		::SendMessageW( m_pwLast->Wnd(), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(CSecureWString( _DEC_WS_0F84A0BC_Last___FFFF_ ).c_str()) );
		::SendMessageW( m_pwFirst->Wnd(), EM_SETLIMITTEXT, 20, 0 );
		::SendMessageW( m_pwLast->Wnd(), EM_SETLIMITTEXT, 20, 0 );
		return true;
	}

	/**
	 * Fills the region list from the session.
	 **/
	void CEmulatorBar::FillRegions() {
		if ( !m_pwRegion || !m_pepProcess || !m_pepProcess->IsEmulated() ) { return; }
		const uint64_t ui64Layout = m_pepProcess->EmulatorLayout();
		const int32_t i32Active = m_pepProcess->ActiveRegion();
		if ( ui64Layout == m_ui64Layout ) {
			for ( size_t I = 0; I < m_vViews.size(); ++I ) {
				if ( m_vViews[I] == i32Active ) {
					m_bUpdating = true;
					::SendMessageW( m_pwRegion->Wnd(), CB_SETCURSEL, WPARAM( I ), 0 );
					m_bUpdating = false;
					break;
				}
			}
			return;
		}
		m_ui64Layout = ui64Layout;
		m_bUpdating = true;
		try {
			::SendMessageW( m_pwRegion->Wnd(), CB_RESETCONTENT, 0, 0 );
			m_vViews.clear();
			const std::vector<CEmulatorSession::MX_REGION> vRegions = m_pepProcess->EmulatedRegions();
			{
				CSecureWString swsAll = _DEC_WS_E071CBAB_All_Regions__Stacked_;
				::SendMessageW( m_pwRegion->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsAll.c_str()) );
				m_vViews.push_back( CProcess::MX_ALL_REGIONS );
			}
			for ( uint32_t I = 0; I < uint32_t( vRegions.size() ); ++I ) {
				const CEmulatorSession::MX_REGION & rRegion = vRegions[I];
				CSecureWString swsItem = std::to_wstring( I );
				swsItem += Dot();
				swsItem += rRegion.swsName;
				swsItem += _DEC_WS_673D13AA____;
				if ( rRegion.ui32UnitBits != 8 ) {
					swsItem += std::to_wstring( rRegion.ui32UnitBits );
					swsItem += _DEC_WS_D40180FE__bit_units;
				}
				else if ( rRegion.bHasRange ) {
					const uint32_t ui32Digits = Digits( rRegion.ui64Last );
					swsItem += Hex( rRegion.ui64First, ui32Digits );
					swsItem.push_back( wchar_t( 0x2013 ) );
					swsItem += Hex( rRegion.ui64Last, ui32Digits );
				}
				else { swsItem += _DEC_WS_887AD319_range_unknown; }
				swsItem += _DEC_WS_90B077E1__;
				::SendMessageW( m_pwRegion->Wnd(), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(swsItem.c_str()) );
				m_vViews.push_back( int32_t( I ) );
			}
			size_t sSel = 0;
			for ( size_t I = 0; I < m_vViews.size(); ++I ) {
				if ( m_vViews[I] == i32Active ) { sSel = I; }
			}
			::SendMessageW( m_pwRegion->Wnd(), CB_SETCURSEL, WPARAM( sSel ), 0 );
		}
		catch ( ... ) {}
		m_bUpdating = false;
	}

	/**
	 * Positions and shows the children for the mode.
	 **/
	void CEmulatorBar::Layout() {
		if ( !m_pwViewEmulated ) { return; }
		const LSW_RECT rClient = ClientRect();
		const int iH = int( rClient.Height() );
		const int iCtrlH = FontHeight( MX_F_NORMAL ) + Scale( 10 );
		const int iButtonH = std::max( Scale( 26 ), iCtrlH );
		const int iGap = Scale( 8 );
		const bool bOffer = m_mMode == MX_M_OFFER, bEmu = m_mMode == MX_M_EMULATED;
		const bool bRange = bEmu && NeedsRange();
		HDC hDc = ::GetDC( Wnd() );
		auto fWidth = [&]( const CSecureWString &_swsText, MX_FONTS _fFont ) { return hDc ? TextWidth( hDc, _swsText.c_str(), _fFont ) : int( _swsText.size() ) * Scale( 7 ); };
		auto fShow = [&]( CWidget * _pwControl, bool _bShow ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			const bool bVisible = (::GetWindowLongW( _pwControl->Wnd(), GWL_STYLE ) & WS_VISIBLE) != 0;
			if ( bVisible != _bShow ) { ::ShowWindow( _pwControl->Wnd(), _bShow ? SW_SHOWNA : SW_HIDE ); }
		};
		auto fPlace = [&]( CWidget * _pwControl, int _iX, int _iW, int _iCtlH, int _iDropH ) {
			if ( !_pwControl || !_pwControl->Wnd() ) { return; }
			::SetWindowPos( _pwControl->Wnd(), NULL, _iX, (iH - _iCtlH) / 2, std::max( _iW, 0 ), _iDropH ? _iDropH : _iCtlH, SWP_NOZORDER | SWP_NOACTIVATE );
		};
		fShow( m_pwViewEmulated, bOffer );
		fShow( m_pwRegion, bEmu );
		fShow( m_pwRefresh, bEmu );
		fShow( m_pwProcess, bEmu );
		fShow( m_pwFirst, bRange );
		fShow( m_pwLast, bRange );
		fShow( m_pwSetRange, bRange );

		int iRight = int( rClient.right ) - Scale( 10 );
		const int iChipW = Scale( 16 ) + Scale( 6 ) + fWidth( _DEC_WS_651F0F69_Emulator, MX_F_BOLD ) + Scale( 20 );
		int iX = Scale( 10 ) + iChipW + Scale( 12 );
		if ( bOffer ) {
			const int iW = ButtonWidth( m_pwViewEmulated );
			iRight -= iW;
			fPlace( m_pwViewEmulated, iRight, iW, iButtonH, 0 );
			m_iInfoLeft = iX;
			m_iInfoRight = iRight - iGap;
		}
		else if ( bEmu ) {
			const int iProcW = ButtonWidth( m_pwProcess ), iRefW = ButtonWidth( m_pwRefresh );
			iRight -= iProcW;
			fPlace( m_pwProcess, iRight, iProcW, iButtonH, 0 );
			iRight -= iGap + iRefW;
			fPlace( m_pwRefresh, iRight, iRefW, iButtonH, 0 );
			const CSecureWString swsName = ProcessName();
			iX += Scale( 14 ) + fWidth( swsName, MX_F_BOLD ) + Scale( 16 );
			iX += fWidth( _DEC_WS_62DAB95B_Region_, MX_F_NORMAL ) + Scale( 6 );
			const int iComboW = std::clamp( (iRight - iX) / 2, Scale( 160 ), Scale( 330 ) );
			fPlace( m_pwRegion, iX, iComboW, iCtrlH, Scale( 320 ) );
			iX += iComboW + Scale( 12 );
			if ( bRange ) {
				const int iEditW = Scale( 100 );
				fPlace( m_pwFirst, iX, iEditW, iCtrlH, 0 );
				iX += iEditW + Scale( 6 );
				fPlace( m_pwLast, iX, iEditW, iCtrlH, 0 );
				iX += iEditW + Scale( 6 );
				const int iSetW = ButtonWidth( m_pwSetRange );
				fPlace( m_pwSetRange, iX, iSetW, iButtonH, 0 );
				iX += iSetW + Scale( 12 );
			}
			m_iInfoLeft = iX;
			m_iInfoRight = iRight - iGap;
		}
		if ( hDc ) { ::ReleaseDC( Wnd(), hDc ); }
		::InvalidateRect( Wnd(), NULL, FALSE );
	}

	/**
	 * Determines whether the region shown needs a range from the user.
	 *
	 * \return Returns true if a single region without a known range is selected.
	 **/
	bool CEmulatorBar::NeedsRange() const {
		if ( !m_pepProcess || m_pepProcess->ActiveRegion() == CProcess::MX_ALL_REGIONS ) { return false; }
		const std::vector<CEmulatorSession::MX_REGION> vRegions = m_pepProcess->EmulatedRegions();
		const uint32_t ui32View = uint32_t( m_pepProcess->ActiveRegion() );
		return ui32View < vRegions.size() && vRegions[ui32View].ui32UnitBits == 8 && (!vRegions[ui32View].bHasRange || vRegions[ui32View].bRangeFromUser);
	}

	/**
	 * Gets the description of the region shown (flags and size).
	 *
	 * \return Returns the text.
	 **/
	CSecureWString CEmulatorBar::RegionInfo() const {
		CSecureWString swsRet;
		if ( !m_pepProcess || !m_pepProcess->IsEmulated() ) { return swsRet; }
		const std::vector<CEmulatorSession::MX_REGION> vRegions = m_pepProcess->EmulatedRegions();
		if ( vRegions.empty() ) { return _DEC_WS_815555CE_The_emulator_reports_no_memory_regions__is_a_game_loaded___; }
		const int32_t i32View = m_pepProcess->ActiveRegion();
		if ( i32View == CProcess::MX_ALL_REGIONS ) {
			const size_t sShown = m_pepProcess->Segments().size();
			swsRet = Dec( sShown );
			swsRet += sShown == 1 ? _DEC_WS_EC71B637__region : _DEC_WS_A35F1BB2__regions;
			if ( sShown < vRegions.size() ) {
				swsRet += _DEC_WS_E1E89EA7___;
				swsRet += Dec( vRegions.size() - sShown );
				swsRet += _DEC_WS_6ED383E1__cannot_be_shown_;
			}
			swsRet += Dot();
			swsRet += _DEC_WS_4FF441D7_Addresses_start_over_at_each_region_;
			return swsRet;
		}
		if ( i32View < 0 || uint32_t( i32View ) >= vRegions.size() ) { return swsRet; }
		const CEmulatorSession::MX_REGION & rRegion = vRegions[size_t( i32View )];
		if ( rRegion.ui32UnitBits != 8 ) {
			swsRet = _DEC_WS_6DA15951_This_region_uses_;
			swsRet += std::to_wstring( rRegion.ui32UnitBits );
			swsRet += _DEC_WS_ADEA9829__bit_address_units__which_the_hex_editor_cannot_show_yet_;
			return swsRet;
		}
		if ( !rRegion.bHasRange ) { return _DEC_WS_755A9E95_The_emulator_does_not_give_this_region___s_range___Enter_the_first_and_last_addresses_to_show_; }
		struct MX_FLAG {
			uint32_t													ui32Flag;
			CSecureWString												swsName;
		};
		const MX_FLAG fFlags[] = {
			{ MHSX_EMF_READ, _DEC_WS_3865EE59_Read },
			{ MHSX_EMF_WRITE, _DEC_WS_BCAA555B_Write },
			{ MHSX_EMF_EXECUTE, _DEC_WS_30DE2942_Execute },
			{ MHSX_EMF_RAM, _DEC_WS_717660A5_RAM },
			{ MHSX_EMF_ROM, _DEC_WS_EFF54D2B_ROM },
			{ MHSX_EMF_IO, _DEC_WS_74750B31_I_O },
			{ MHSX_EMF_BUS, _DEC_WS_171B2D89_Bus },
			{ MHSX_EMF_PHYSICAL, _DEC_WS_2E5F525E_Physical },
			{ MHSX_EMF_VOLATILE, _DEC_WS_073AFEE0_Volatile },
			{ MHSX_EMF_SCAN, _DEC_WS_64811C90_Scan },
		};
		swsRet = SizeText( rRegion.Size() );
		if ( !rRegion.ui32Flags ) {
			swsRet += Dot();
			swsRet += _DEC_WS_8A2B6817_Capabilities_unknown;
		}
		for ( const auto & fFlag : fFlags ) {
			if ( !(rRegion.ui32Flags & fFlag.ui32Flag) ) { continue; }
			swsRet += Dot();
			swsRet += fFlag.swsName;
		}
		if ( rRegion.DescribedReadOnly() || !m_pepProcess->CanWriteEmulatedMemory() ) {
			swsRet += Dot();
			swsRet += _DEC_WS_64CEDE65_Read_only;
		}
		return swsRet;
	}

	/**
	 * Gets the width of a button that shows its text.
	 *
	 * \param _pwButton The button.
	 * \return Returns the width in pixels.
	 **/
	int CEmulatorBar::ButtonWidth( const CWidget * _pwButton ) const {
		if ( !_pwButton || !_pwButton->Wnd() ) { return 0; }
		const std::wstring wsText = ControlText( _pwButton );
		int iW = Scale( 72 );
		HDC hDc = ::GetDC( Wnd() );
		if ( hDc ) {
			iW = std::max( iW, TextWidth( hDc, wsText.c_str(), MX_F_NORMAL ) + Scale( 24 ) );
			::ReleaseDC( Wnd(), hDc );
		}
		return iW;
	}

	/**
	 * Parses an address typed by the user (hexadecimal, with an optional $ or 0x).
	 *
	 * \param _pwEdit The edit control.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the text is a valid address.
	 **/
	bool CEmulatorBar::ParseAddress( const CWidget * _pwEdit, uint64_t &_ui64Value ) {
		std::wstring wsText = ControlText( _pwEdit );
		while ( wsText.size() && (wsText.front() == L' ' || wsText.front() == L'\t') ) { wsText.erase( wsText.begin() ); }
		while ( wsText.size() && (wsText.back() == L' ' || wsText.back() == L'\t') ) { wsText.pop_back(); }
		size_t sPos = 0;
		if ( wsText.size() > sPos && wsText[sPos] == L'$' ) { ++sPos; }
		else if ( wsText.size() > sPos + 1 && wsText[sPos] == L'0' && (wsText[sPos+1] == L'x' || wsText[sPos+1] == L'X') ) { sPos += 2; }
		if ( sPos >= wsText.size() || wsText.size() - sPos > 16 ) { return false; }
		uint64_t ui64Val = 0;
		for ( ; sPos < wsText.size(); ++sPos ) {
			const wchar_t wcC = wsText[sPos];
			uint32_t ui32D;
			if ( wcC >= L'0' && wcC <= L'9' ) { ui32D = uint32_t( wcC - L'0' ); }
			else if ( wcC >= L'a' && wcC <= L'f' ) { ui32D = uint32_t( wcC - L'a' + 10 ); }
			else if ( wcC >= L'A' && wcC <= L'F' ) { ui32D = uint32_t( wcC - L'A' + 10 ); }
			else { return false; }
			ui64Val = (ui64Val << 4) | ui32D;
		}
		_ui64Value = ui64Val;
		return true;
	}

	/**
	 * Starts or stops the refresh timer for the mode.
	 **/
	void CEmulatorBar::UpdateTimer() {
		if ( !Wnd() ) { return; }
		if ( m_mMode == MX_M_EMULATED ) { ::SetTimer( Wnd(), MX_REFRESH_TIMER, 1500, NULL ); }
		else { ::KillTimer( Wnd(), MX_REFRESH_TIMER ); }
	}

	/**
	 * Draws the control.
	 **/
	void CEmulatorBar::Draw( HDC _hDc, const LSW_RECT &_rClient ) {
		const MX_COLORS & cColors = Colors();
		const int iH = int( _rClient.Height() );
		{
			LSW_RECT rLine( _rClient.left, _rClient.bottom - 1, _rClient.right, _rClient.bottom );
			::FillRect( _hDc, &rLine, lsw::CBase::BrushCache().Brush( cColors.crBorder ) );
		}
		if ( m_mMode == MX_M_HIDDEN ) { return; }
		const UINT uiLine = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX;
		const CSecureWString swsChip = _DEC_WS_651F0F69_Emulator;
		const int iChipH = FontHeight( MX_F_BOLD ) + Scale( 8 );
		const int iChipW = Scale( 16 ) + Scale( 6 ) + TextWidth( _hDc, swsChip.c_str(), MX_F_BOLD ) + Scale( 20 );
		LSW_RECT rChip( Scale( 10 ), (iH - iChipH) / 2, Scale( 10 ) + iChipW, (iH - iChipH) / 2 + iChipH );
		FillRoundRect( _hDc, rChip, Scale( 4 ), cColors.crCard, cColors.crBorder, true );
		LSW_RECT rIcon( rChip.left + Scale( 8 ), rChip.top, rChip.left + Scale( 8 ) + Scale( 16 ), rChip.bottom );
		if ( Font( MX_F_ICON ) ) { Icon( _hDc, wchar_t( 0xE7FC ), rIcon, cColors.crAccent ); }
		else { Text( _hDc, CSecureWString( 1, wchar_t( 0x25A3 ) ).c_str(), rIcon, MX_F_NORMAL, cColors.crAccent, DT_CENTER | DT_VCENTER | DT_SINGLELINE ); }
		LSW_RECT rChipText( rIcon.right + Scale( 6 ), rChip.top, rChip.right - Scale( 8 ), rChip.bottom );
		Text( _hDc, swsChip.c_str(), rChipText, MX_F_BOLD, cColors.crText, uiLine );
		int iX = int( rChip.right ) + Scale( 12 );

		if ( m_mMode == MX_M_OFFER ) {
			CSecureWString swsText = m_swsExe;
			swsText += _DEC_WS_E76E3E29__exports_the_MHS_X_emulator_interface__so_its_emulated_memory_can_be_used_instead_of_its_own_memory_;
			Text( _hDc, swsText.c_str(), LSW_RECT( m_iInfoLeft, 0, std::max( m_iInfoLeft, m_iInfoRight ), iH ), MX_F_NORMAL, cColors.crText, uiLine );
			return;
		}
		if ( !m_pepProcess ) { return; }
		COLORREF crState = cColors.crGood;
		CSecureWString swsState;
		switch ( m_pepProcess->EmulatorState() ) {
			case CProcess::MX_ES_READY : {
				const bool bFailed = m_pepProcess->EmulatorReadFailed();
				swsState = bFailed ? _DEC_WS_768A169F_Some_reads_failed : _DEC_WS_F33D8391_Live;
				if ( bFailed ) { crState = cColors.crWarning; }
				break;
			}
			case CProcess::MX_ES_NOT_RESPONDING : {
				crState = cColors.crWarning;
				swsState = _DEC_WS_FD7F601D_Not_responding;
				break;
			}
			case CProcess::MX_ES_EXITED : {
				crState = cColors.crBad;
				swsState = _DEC_WS_EB056A6A_The_emulator_has_exited;
				break;
			}
			default : {
				crState = cColors.crBad;
				swsState = _DEC_WS_E0E848CC_Calls_into_the_emulator_failed;
				break;
			}
		}
		{
			const int iDot = Scale( 8 );
			LSW_RECT rDot( iX, (iH - iDot) / 2, iX + iDot, (iH - iDot) / 2 + iDot );
			FillRoundRect( _hDc, rDot, iDot / 2, crState, crState, false );
			iX += iDot + Scale( 6 );
			const CSecureWString swsName = ProcessName();
			const int iNameW = TextWidth( _hDc, swsName.c_str(), MX_F_BOLD );
			Text( _hDc, swsName.c_str(), LSW_RECT( iX, 0, iX + iNameW, iH ), MX_F_BOLD, cColors.crText, uiLine );
			iX += iNameW + Scale( 16 );
			const CSecureWString swsRegion = _DEC_WS_62DAB95B_Region_;
			const int iRegW = TextWidth( _hDc, swsRegion.c_str(), MX_F_NORMAL );
			Text( _hDc, swsRegion.c_str(), LSW_RECT( iX, 0, iX + iRegW, iH ), MX_F_NORMAL, cColors.crSubtle, uiLine );
		}
		const int iLeft = m_iInfoLeft, iRight = std::max( m_iInfoLeft, m_iInfoRight );
		CSecureWString swsInfo = swsState;
		const CSecureWString swsRegionInfo = RegionInfo();
		if ( swsRegionInfo.size() ) {
			swsInfo += Dot();
			swsInfo += swsRegionInfo;
		}
		int iCaretW = 0;
		if ( m_swsCaret.size() ) {
			iCaretW = std::min( TextWidth( _hDc, m_swsCaret.c_str(), MX_F_MONO ) + Scale( 4 ), (iRight - iLeft) / 2 );
			Text( _hDc, m_swsCaret.c_str(), LSW_RECT( iRight - iCaretW, 0, iRight, iH ), MX_F_MONO, cColors.crText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX );
			iCaretW += Scale( 12 );
		}
		Text( _hDc, swsInfo.c_str(), LSW_RECT( iLeft, 0, std::max( iLeft, iRight - iCaretW ), iH ), MX_F_NORMAL,
			crState == cColors.crGood ? cColors.crSubtle : crState, uiLine );
	}

	/**
	 * WM_SIZE.
	 **/
	CWidget::LSW_HANDLED CEmulatorBar::Size( WPARAM /*_wParam*/, LONG /*_lWidth*/, LONG /*_lHeight*/ ) {
		Layout();
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_COMMAND from a child.
	 **/
	CWidget::LSW_HANDLED CEmulatorBar::Command( WORD _wCtrlCode, WORD _wId, CWidget * /*_pwSrc*/ ) {
		if ( m_bUpdating || !m_fOnAction ) { return LSW_H_CONTINUE; }
		try {
			switch ( _wId ) {
				case MX_CI_VIEW_EMULATED : {
					m_fOnAction( MX_A_VIEW_EMULATED, 0, 0 );
					return LSW_H_HANDLED;
				}
				case MX_CI_PROCESS : {
					m_fOnAction( MX_A_VIEW_PROCESS, 0, 0 );
					return LSW_H_HANDLED;
				}
				case MX_CI_REFRESH : {
					if ( m_pepProcess ) {
						if ( m_pepProcess->RefreshEmulator( true ) ) { m_fOnAction( MX_A_LAYOUT_CHANGED, 0, 0 ); }
						FillRegions();
						Layout();
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_REGION : {
					if ( _wCtrlCode == CBN_SELCHANGE ) {
						const LRESULT lrSel = ::SendMessageW( m_pwRegion->Wnd(), CB_GETCURSEL, 0, 0 );
						if ( lrSel >= 0 && size_t( lrSel ) < m_vViews.size() ) {
							m_fOnAction( MX_A_SELECT_VIEW, uint64_t( int64_t( m_vViews[size_t( lrSel )] ) ), 0 );
							FillRegions();
							Layout();
						}
					}
					return LSW_H_HANDLED;
				}
				case MX_CI_SET_RANGE : {
					uint64_t ui64First = 0, ui64Last = 0;
					if ( !ParseAddress( m_pwFirst, ui64First ) || !ParseAddress( m_pwLast, ui64Last ) || ui64Last < ui64First ) {
						lsw::CBase::MessageBoxError( Wnd(), CSecureWString( _DEC_WS_61B759C7_Enter_the_first_and_last_addresses_in_hexadecimal__for_example__0000_and__FFFF____The_last_address_must_not_be_below_the_first_ ).c_str(),
							CSecureWString( _DEC_WS_BE32B49C_Set_Range ).c_str() );
						return LSW_H_HANDLED;
					}
					m_fOnAction( MX_A_SET_RANGE, ui64First, ui64Last );
					FillRegions();
					Layout();
					return LSW_H_HANDLED;
				}
				default : {}
			}
		}
		catch ( ... ) {}
		return LSW_H_CONTINUE;
	}

	/**
	 * WM_TIMER.
	 **/
	CWidget::LSW_HANDLED CEmulatorBar::Timer( UINT_PTR _uiptrId, TIMERPROC /*_tpProc*/ ) {
		if ( _uiptrId != MX_REFRESH_TIMER ) { return LSW_H_CONTINUE; }
		try {
			if ( m_mMode == MX_M_EMULATED && m_pepProcess ) {
				if ( m_pepProcess->EmulatorState() != CProcess::MX_ES_NOT_RESPONDING && m_pepProcess->RefreshEmulator( false ) && m_fOnAction ) {
					m_fOnAction( MX_A_LAYOUT_CHANGED, 0, 0 );
				}
				if ( m_pepProcess && m_pepProcess->EmulatorLayout() != m_ui64Layout ) {
					FillRegions();
					Layout();
				}
				SetCaret( m_ui64Caret );
				::InvalidateRect( Wnd(), NULL, FALSE );
			}
		}
		catch ( ... ) {}
		return LSW_H_HANDLED;
	}

}	// namespace mx
