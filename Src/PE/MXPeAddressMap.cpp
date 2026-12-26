#include "MXPeAddressMap.h"

#include "../Strings/MXStringDecoder.h"
#include "MXPeCoff.h"
#include "MXPeFormat.h"
#include "MXPeResources.h"

#include <algorithm>
#include <cstring>
#include <functional>

namespace mx {

	namespace {

		std::wstring													LowerW( const std::wstring &_wsText ) {
			std::wstring wsRet = _wsText;
			for ( auto & aC : wsRet ) {
				if ( aC >= L'A' && aC <= L'Z' ) { aC = wchar_t( aC + 32 ); }
			}
			return wsRet;
		}

		std::wstring													TrimW( const std::wstring &_wsText ) {
			size_t sStart = 0, sEnd = _wsText.size();
			while ( sStart < sEnd && (_wsText[sStart] == L' ' || _wsText[sStart] == L'\t' || _wsText[sStart] == L'\r' || _wsText[sStart] == L'\n') ) { ++sStart; }
			while ( sEnd > sStart && (_wsText[sEnd-1] == L' ' || _wsText[sEnd-1] == L'\t' || _wsText[sEnd-1] == L'\r' || _wsText[sEnd-1] == L'\n') ) { --sEnd; }
			return _wsText.substr( sStart, sEnd - sStart );
		}

		uint64_t														AlignUp( uint64_t _ui64Value, uint64_t _ui64Align ) {
			if ( _ui64Align <= 1 ) { return _ui64Value; }
			const uint64_t ui64Rem = _ui64Value % _ui64Align;
			if ( !ui64Rem ) { return _ui64Value; }
			const uint64_t ui64Add = _ui64Align - ui64Rem;
			return _ui64Value > UINT64_MAX - ui64Add ? UINT64_MAX : _ui64Value + ui64Add;
		}

		bool															IdentChar( wchar_t _wcC ) {
			return (_wcC >= L'0' && _wcC <= L'9') || (_wcC >= L'A' && _wcC <= L'Z') || (_wcC >= L'a' && _wcC <= L'z') || _wcC == L'_' || _wcC == L'.' || _wcC == L'$' || _wcC == L'@' ||
				_wcC == L'?' || _wcC == L'`' || _wcC == L'!';
		}

		int																HexVal( wchar_t _wcC ) {
			if ( _wcC >= L'0' && _wcC <= L'9' ) { return int( _wcC - L'0' ); }
			if ( _wcC >= L'A' && _wcC <= L'F' ) { return int( _wcC - L'A' ) + 10; }
			if ( _wcC >= L'a' && _wcC <= L'f' ) { return int( _wcC - L'a' ) + 10; }
			return -1;
		}

		bool															ParseDigits( const std::wstring &_wsDigits, uint32_t _ui32Base, uint64_t &_ui64Value ) {
			uint64_t ui64Ret = 0;
			size_t sDigits = 0;
			for ( wchar_t wcC : _wsDigits ) {
				if ( wcC == L'`' || wcC == L'_' ) { continue; }
				const int iV = HexVal( wcC );
				if ( iV < 0 || uint32_t( iV ) >= _ui32Base ) { return false; }
				if ( ui64Ret > (UINT64_MAX - uint64_t( iV )) / _ui32Base ) { return false; }
				ui64Ret = ui64Ret * _ui32Base + uint64_t( iV );
				++sDigits;
			}
			if ( !sDigits ) { return false; }
			_ui64Value = ui64Ret;
			return true;
		}

		struct MX_SIGNED {
			bool														bNeg = false;
			uint64_t													ui64Mag = 0;
		};

		bool															AddSigned( MX_SIGNED &_sA, const MX_SIGNED &_sB, bool _bSubtract ) {
			const bool bBNeg = _bSubtract ? !_sB.bNeg : _sB.bNeg;
			if ( _sA.bNeg == bBNeg ) {
				if ( _sA.ui64Mag > UINT64_MAX - _sB.ui64Mag ) { return false; }
				_sA.ui64Mag += _sB.ui64Mag;
			}
			else if ( _sA.ui64Mag >= _sB.ui64Mag ) { _sA.ui64Mag -= _sB.ui64Mag; }
			else {
				_sA.ui64Mag = _sB.ui64Mag - _sA.ui64Mag;
				_sA.bNeg = bBNeg;
			}
			if ( !_sA.ui64Mag ) { _sA.bNeg = false; }
			return true;
		}

	}	// namespace

	// == Functions.
	/**
	 * Prepares the map of a PE file.
	 *
	 * \param _poPe The PE file, which must remain valid while the map is used.
	 * \return Returns true if the map was prepared.
	 **/
	bool CPeAddressMap::Prepare( const CPeObject &_poPe ) {
		m_ppoPe = &_poPe;
		m_vSections.clear();
		m_vFields.clear();
		m_vSpans.clear();
		m_vExports.clear();
		m_vFixups.clear();
		m_vCoffSymbols.clear();
		const uint64_t ui64SectAlign = _poPe.SectionAlignment() ? _poPe.SectionAlignment() : 0x1000;
		m_bLowAlignment = _poPe.SectionAlignment() && _poPe.SectionAlignment() < 0x1000;
		m_ui64HeaderSpan = std::max<uint64_t>( AlignUp( _poPe.SizeOfHeaders(), ui64SectAlign ), _poPe.SizeOfHeaders() );
		m_ui64RawEnd = std::min<uint64_t>( _poPe.SizeOfHeaders(), _poPe.FileSize() );
		const auto & vSects = _poPe.Sections();
		for ( size_t I = 0; I < vSects.size(); ++I ) {
			const auto & aS = vSects[I];
			MX_SECTION_MAP smMap;
			smMap.wsName = Wide( _poPe.SectionName( I ) );
			smMap.ui64RawStart = aS.PointerToRawData;
			smMap.ui64RawSize = aS.PointerToRawData ? aS.SizeOfRawData : 0;
			smMap.ui64VirtStart = aS.VirtualAddress;
			smMap.ui64VirtSize = AlignUp( aS.Misc.VirtualSize ? aS.Misc.VirtualSize : aS.SizeOfRawData, ui64SectAlign );
			smMap.ui64FileSpan = std::min( smMap.ui64RawSize, smMap.ui64VirtSize );
			smMap.ui64LoaderRawStart = m_bLowAlignment ? smMap.ui64RawStart : (smMap.ui64RawStart & ~uint64_t( 0x1FF ));
			smMap.ui32Characteristics = aS.Characteristics;
			if ( smMap.ui64RawSize ) { m_ui64RawEnd = std::max( m_ui64RawEnd, std::min( smMap.ui64RawStart + smMap.ui64RawSize, _poPe.FileSize() ) ); }
			m_vSections.push_back( smMap );
		}
		const auto & vDirs = _poPe.DataDirectory();
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_SECURITY && vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress && vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size ) {
			m_ui64CertStart = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			m_ui64CertSize = vDirs[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size;
		}
		else { m_ui64CertStart = m_ui64CertSize = 0; }
		try {
			BuildFields();
			BuildSpans();
		}
		catch ( ... ) {
			m_vFields.clear();
			m_vSpans.clear();
			m_vExports.clear();
			m_vFixups.clear();
			m_vCoffSymbols.clear();
			return false;
		}
		return true;
	}

	/**
	 * Converts an address.
	 *
	 * \param _ui64Value The address.
	 * \param _ui8Kind The kind of the address (MX_KIND; not MX_K_AUTO).
	 * \return Returns the conversion.
	 **/
	CPeAddressMap::MX_RESULT CPeAddressMap::Convert( uint64_t _ui64Value, uint8_t _ui8Kind ) const {
		MX_RESULT rRes;
		rRes.ui8Kind = _ui8Kind;
		rRes.ui64Input = _ui64Value;
		if ( !m_ppoPe ) { return rRes; }
		const uint64_t ui64Base = m_ppoPe->ImageBase();
		switch ( _ui8Kind ) {
			case MX_K_VA : {
				rRes.bVa = true;
				rRes.ui64Va = _ui64Value;
				if ( _ui64Value < ui64Base ) {
					rRes.ui8Region = MX_R_BELOW_BASE;
					rRes.vNotes.push_back( _DEC_WS_0FFF0F87_The_address_is_below_the_image_base_ + Format( ui64Base, MX_K_VA ) + _DEC_WS_FFD8DF62___so_it_is_not_part_of_this_image_as_it_is_mapped_at_its_preferred_base_ );
					return rRes;
				}
				rRes.bRva = true;
				rRes.ui64Rva = _ui64Value - ui64Base;
				FromRva( rRes );
				break;
			}
			case MX_K_OFFSET : {
				rRes.bOffset = true;
				rRes.ui64Offset = _ui64Value;
				FromOffset( rRes );
				break;
			}
			default : {
				rRes.ui8Kind = MX_K_RVA;
				rRes.bRva = true;
				rRes.ui64Rva = _ui64Value;
				FromRva( rRes );
			}
		}
		if ( rRes.bRva && !rRes.bVa ) {
			if ( rRes.ui64Rva <= UINT64_MAX - ui64Base ) {
				rRes.bVa = true;
				rRes.ui64Va = ui64Base + rRes.ui64Rva;
			}
		}
		if ( rRes.bVa && !m_ppoPe->Is64() && rRes.ui64Va > 0xFFFFFFFFULL ) {
			rRes.vNotes.push_back( _DEC_WS_518327D4_The_virtual_address_does_not_fit_in_32_bits__so_a_32_bit_process_cannot_reach_it_ );
		}
		try {
			Describe( rRes );
		}
		catch ( ... ) {}
		return rRes;
	}

	/**
	 * Parses an address expression.  Numbers, + and -, parentheses, ImageBase, EntryPoint, SizeOfImage, section names, export
	 *	names, and COFF symbol names are accepted, and a leading va:, rva:, or off: selects the kind.  Symbols take the value of the kind being parsed.
	 *
	 * \param _wsText The expression.
	 * \param _ui8Kind The kind requested (MX_KIND, including MX_K_AUTO).
	 * \param _bHex True if numbers without a prefix or suffix are hexadecimal.
	 * \param _ui64Value Receives the value.
	 * \param _ui8Resolved Receives the kind of the value (never MX_K_AUTO).
	 * \param _wsError Receives the reason the expression is invalid.
	 * \return Returns true if the expression was parsed.
	 **/
	bool CPeAddressMap::Parse( const std::wstring &_wsText, uint8_t _ui8Kind, bool _bHex, uint64_t &_ui64Value, uint8_t &_ui8Resolved, std::wstring &_wsError ) const {
		_wsError.clear();
		std::wstring wsText = TrimW( _wsText );
		if ( wsText.size() > 1024 ) {
			_wsError = _DEC_WS_5EEBAA1A_The_expression_is_too_long_;
			return false;
		}
		uint8_t ui8Kind = _ui8Kind > MX_K_AUTO ? uint8_t( MX_K_AUTO ) : _ui8Kind;
		{
			const std::wstring wsLow = LowerW( wsText );
			const std::pair<std::wstring, uint8_t> pPrefixes[] = {
				{ _DEC_WS_9284EE21_offset_, MX_K_OFFSET }, { _DEC_WS_0935B96D_file_, MX_K_OFFSET }, { _DEC_WS_FBF09A48_off_, MX_K_OFFSET }, { _DEC_WS_9772C05A_fo_, MX_K_OFFSET },
				{ _DEC_WS_0AE420BD_rva_, MX_K_RVA }, { _DEC_WS_15D74EA4_va_, MX_K_VA },
			};
			for ( const auto & aP : pPrefixes ) {
				if ( wsLow.compare( 0, aP.first.size(), aP.first ) == 0 ) {
					ui8Kind = aP.second;
					wsText = TrimW( wsText.substr( aP.first.size() ) );
					break;
				}
			}
		}
		if ( wsText.empty() ) {
			_wsError = _DEC_WS_071209F7_Type_an_address_or_an_expression_;
			return false;
		}
		const uint8_t ui8SymKind = ui8Kind == MX_K_AUTO ? uint8_t( MX_K_RVA ) : ui8Kind;
		size_t sPos = 0;
		bool bImageBase = false;
		uint32_t ui32Depth = 0;
		auto fSkip = [&]() {
			while ( sPos < wsText.size() && (wsText[sPos] == L' ' || wsText[sPos] == L'\t') ) { ++sPos; }
		};
		std::function<bool ( MX_SIGNED & )> fExpr;
		std::function<bool ( MX_SIGNED & )> fFactor;
		fFactor = [&]( MX_SIGNED &_sOut ) -> bool {
			fSkip();
			if ( sPos >= wsText.size() ) {
				_wsError = _DEC_WS_B07276C6_The_expression_ends_too_early_;
				return false;
			}
			const wchar_t wcC = wsText[sPos];
			if ( wcC == L'(' ) {
				if ( ++ui32Depth > 32 ) {
					_wsError = _DEC_WS_E3586666_Parentheses_are_nested_too_deeply_;
					return false;
				}
				++sPos;
				if ( !fExpr( _sOut ) ) { return false; }
				fSkip();
				if ( sPos >= wsText.size() || wsText[sPos] != L')' ) {
					_wsError = _DEC_WS_E0741A06_A_closing_parenthesis_is_missing_;
					return false;
				}
				++sPos;
				--ui32Depth;
				return true;
			}
			if ( wcC == L'-' || wcC == L'+' ) {
				++sPos;
				if ( ++ui32Depth > 32 ) {
					_wsError = _DEC_WS_4A650356_The_expression_is_nested_too_deeply_;
					return false;
				}
				MX_SIGNED sInner;
				if ( !fFactor( sInner ) ) { return false; }
				--ui32Depth;
				_sOut = sInner;
				if ( wcC == L'-' && _sOut.ui64Mag ) { _sOut.bNeg = !_sOut.bNeg; }
				return true;
			}
			bool bDecimal = false;
			if ( wcC == L'#' ) {
				bDecimal = true;
				++sPos;
			}
			const size_t sStart = sPos;
			while ( sPos < wsText.size() && IdentChar( wsText[sPos] ) ) { ++sPos; }
			const std::wstring wsTok = wsText.substr( sStart, sPos - sStart );
			if ( wsTok.empty() ) {
				_wsError = _DEC_WS_0D437A29_Unexpected_character__ + std::wstring( 1, wcC );
				return false;
			}
			uint64_t ui64V = 0;
			const std::wstring wsLow = LowerW( wsTok );
			if ( bDecimal ) {
				if ( !ParseDigits( wsTok, 10, ui64V ) ) {
					_wsError = _DEC_WS_E505B1E3_Not_a_decimal_number__ + wsTok;
					return false;
				}
			}
			else if ( wsLow.size() > 2 && wsLow[0] == L'0' && wsLow[1] == L'x' ) {
				if ( !ParseDigits( wsTok.substr( 2 ), 16, ui64V ) ) {
					_wsError = _DEC_WS_5DE47295_Not_a_hexadecimal_number__or_too_large__ + wsTok;
					return false;
				}
			}
			else if ( wsLow.size() > 2 && wsLow[0] == L'0' && wsLow[1] == L'n' && ParseDigits( wsTok.substr( 2 ), 10, ui64V ) ) {}
			else if ( wsLow.size() > 1 && wsLow.back() == L'h' && HexVal( wsLow[0] ) >= 0 && ParseDigits( wsTok.substr( 0, wsTok.size() - 1 ), 16, ui64V ) ) {}
			else if ( _bHex && ParseDigits( wsTok, 16, ui64V ) ) {}
			else if ( !_bHex && ParseDigits( wsTok, 10, ui64V ) ) {}
			else if ( HexVal( wsTok[0] ) >= 0 && wsTok[0] >= L'0' && wsTok[0] <= L'9' ) {
				_wsError = (_bHex ? _DEC_WS_5DE47295_Not_a_hexadecimal_number__or_too_large__ : _DEC_WS_456A2F22_Not_a_decimal_number__or_too_large__use_0x_for_hexadecimal___) + wsTok;
				return false;
			}
			else {
				if ( wsLow == _DEC_WS_D53537C8_imagebase ) { bImageBase = true; }
				if ( !Symbol( wsTok, ui8SymKind, ui64V ) ) {
					_wsError = _DEC_WS_30221533_Unknown_symbol_or_invalid_number__ + wsTok;
					return false;
				}
			}
			_sOut.bNeg = false;
			_sOut.ui64Mag = ui64V;
			return true;
		};
		auto fTerm = [&]( MX_SIGNED &_sOut ) -> bool {
			if ( !fFactor( _sOut ) ) { return false; }
			while ( true ) {
				fSkip();
				if ( sPos >= wsText.size() || wsText[sPos] != L'*' ) { return true; }
				++sPos;
				MX_SIGNED sB;
				if ( !fFactor( sB ) ) { return false; }
				if ( sB.ui64Mag && _sOut.ui64Mag > UINT64_MAX / sB.ui64Mag ) {
					_wsError = _DEC_WS_EFB4BAC5_The_result_is_larger_than_64_bits_;
					return false;
				}
				_sOut.ui64Mag *= sB.ui64Mag;
				_sOut.bNeg = _sOut.ui64Mag ? (_sOut.bNeg != sB.bNeg) : false;
			}
		};
		fExpr = [&]( MX_SIGNED &_sOut ) -> bool {
			if ( !fTerm( _sOut ) ) { return false; }
			while ( true ) {
				fSkip();
				if ( sPos >= wsText.size() || (wsText[sPos] != L'+' && wsText[sPos] != L'-') ) { return true; }
				const bool bSub = wsText[sPos] == L'-';
				++sPos;
				MX_SIGNED sB;
				if ( !fTerm( sB ) ) { return false; }
				if ( !AddSigned( _sOut, sB, bSub ) ) {
					_wsError = _DEC_WS_EFB4BAC5_The_result_is_larger_than_64_bits_;
					return false;
				}
			}
		};
		MX_SIGNED sResult;
		if ( !fExpr( sResult ) ) { return false; }
		fSkip();
		if ( sPos < wsText.size() ) {
			_wsError = _DEC_WS_55B62C5A_Unexpected_text__ + wsText.substr( sPos, 24 );
			return false;
		}
		if ( sResult.bNeg ) {
			_wsError = _DEC_WS_61251F03_The_result_is_negative_;
			return false;
		}
		_ui64Value = sResult.ui64Mag;
		if ( ui8Kind == MX_K_AUTO ) {
			const uint64_t ui64Base = m_ppoPe ? m_ppoPe->ImageBase() : 0;
			const uint64_t ui64Size = m_ppoPe ? m_ppoPe->SizeOfImage() : 0;
			ui8Kind = (bImageBase || (ui64Base && _ui64Value >= ui64Base && _ui64Value - ui64Base < std::max<uint64_t>( ui64Size, 1 ))) ? uint8_t( MX_K_VA ) : uint8_t( MX_K_RVA );
		}
		_ui8Resolved = ui8Kind;
		return true;
	}

	/**
	 * Describes where a file offset lies, briefly and quickly: the header field, or the section and distance, or the region.
	 *
	 * \param _ui64Offset The file offset.
	 * \return Returns the description.
	 **/
	std::wstring CPeAddressMap::Locate( uint64_t _ui64Offset ) const {
		if ( !m_ppoPe ) { return std::wstring(); }
		MX_RESULT rRes;
		rRes.ui8Kind = MX_K_OFFSET;
		rRes.bOffset = true;
		rRes.ui64Offset = _ui64Offset;
		FromOffset( rRes );
		if ( m_vFields.size() && _ui64Offset < m_ppoPe->FileSize() ) {
			auto aIt = std::upper_bound( m_vFields.begin(), m_vFields.end(), _ui64Offset, []( uint64_t _ui64V, const MX_FIELD &_fF ) { return _ui64V < _fF.ui64Offset; } );
			size_t sBack = 0;
			while ( aIt != m_vFields.begin() && sBack++ < 4 ) {
				--aIt;
				if ( _ui64Offset - aIt->ui64Offset < aIt->ui32Size ) { return Plus( aIt->wsName, _ui64Offset - aIt->ui64Offset ); }
			}
		}
		if ( rRes.sSection < m_vSections.size() ) {
			std::wstring wsRet = Plus( m_vSections[rRes.sSection].wsName.size() ? m_vSections[rRes.sSection].wsName : std::wstring( _DEC_WS_B2C6BC54__unnamed_ ), rRes.ui64SectionDelta );
			if ( rRes.ui8Region != MX_R_SECTION ) { wsRet += _DEC_WS_E1E89EA7___ + RegionName( rRes.ui8Region ) + _DEC_WS_90B077E1__; }
			return wsRet;
		}
		if ( rRes.ui8Region == MX_R_CERTIFICATES ) { return Plus( RegionName( rRes.ui8Region ), _ui64Offset - m_ui64CertStart ); }
		return RegionName( rRes.ui8Region );
	}

	/**
	 * Splits text into the addresses it lists (separated by lines, commas, semicolons, or tabs).
	 *
	 * \param _wsText The text.
	 * \param _sMax The most addresses to return.
	 * \return Returns the trimmed, nonempty items.
	 **/
	std::vector<std::wstring> CPeAddressMap::SplitList( const std::wstring &_wsText, size_t _sMax ) {
		std::vector<std::wstring> vRet;
		std::wstring wsCur;
		auto fFlush = [&]() {
			const std::wstring wsItem = TrimW( wsCur );
			if ( wsItem.size() && vRet.size() < _sMax ) { vRet.push_back( wsItem.substr( 0, 1024 ) ); }
			wsCur.clear();
		};
		for ( wchar_t wcC : _wsText ) {
			if ( wcC == L'\r' || wcC == L'\n' || wcC == L',' || wcC == L';' || wcC == L'\t' ) {
				fFlush();
				if ( vRet.size() >= _sMax ) { break; }
			}
			else if ( wsCur.size() < 4096 ) { wsCur.push_back( wcC ); }
		}
		fFlush();
		return vRet;
	}

	/**
	 * Gets the symbols an expression can use.
	 *
	 * \return Returns the names.
	 **/
	std::vector<std::wstring> CPeAddressMap::SymbolNames() const {
		std::vector<std::wstring> vRet = { _DEC_WS_F7F61A55_ImageBase, _DEC_WS_C03ED7F8_EntryPoint, _DEC_WS_F49FF776_SizeOfImage, _DEC_WS_97F1426A_SizeOfHeaders };
		for ( const auto & aS : m_vSections ) {
			if ( aS.wsName.size() ) { vRet.push_back( aS.wsName ); }
		}
		return vRet;
	}

	/**
	 * Formats an address of a kind.
	 *
	 * \param _ui64Value The address.
	 * \param _ui8Kind The kind (MX_KIND).
	 * \return Returns the hexadecimal text.
	 **/
	std::wstring CPeAddressMap::Format( uint64_t _ui64Value, uint8_t _ui8Kind ) const {
		if ( _ui8Kind == MX_K_VA ) { return Hex( _ui64Value, (m_ppoPe && m_ppoPe->Is64()) ? 16 : 8 ); }
		return Hex( _ui64Value, 8 );
	}

	/**
	 * Gets the name of a kind.
	 *
	 * \param _ui8Kind The kind (MX_KIND).
	 * \return Returns the name.
	 **/
	std::wstring CPeAddressMap::KindName( uint8_t _ui8Kind ) {
		switch ( _ui8Kind ) {
			case MX_K_OFFSET : { return _DEC_WS_7DA1C37A_File_offset; }
			case MX_K_RVA : { return _DEC_WS_7D43A818_RVA; }
			case MX_K_VA : { return _DEC_WS_ACE3992B_VA; }
			default : { return _DEC_WS_178147BD_Auto_detect; }
		}
	}

	/**
	 * Gets the name of a region.
	 *
	 * \param _ui8Region The region (MX_REGION).
	 * \return Returns the name.
	 **/
	std::wstring CPeAddressMap::RegionName( uint8_t _ui8Region ) {
		switch ( _ui8Region ) {
			case MX_R_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			case MX_R_HEADER_PADDING : { return _DEC_WS_3EA0F63D_Header_page_padding__zero_filled_; }
			case MX_R_SECTION : { return _DEC_WS_4BFEB38E_Section_data; }
			case MX_R_ZERO_FILL : { return _DEC_WS_F869F7F8_Section__past_its_raw_data__zero_filled_; }
			case MX_R_TRUNCATED : { return _DEC_WS_3762AEEB_Section_data_missing_from_the_file; }
			case MX_R_IMAGE_GAP : { return _DEC_WS_DD848BC1_Gap_between_sections__not_accessible_; }
			case MX_R_OUTSIDE_IMAGE : { return _DEC_WS_52AAE248_Outside_the_image; }
			case MX_R_BELOW_BASE : { return _DEC_WS_7A3250D7_Below_the_image_base; }
			case MX_R_RAW_UNMAPPED : { return _DEC_WS_990C94C6_Raw_data_past_the_section_s_virtual_size__not_mapped_; }
			case MX_R_FILE_GAP : { return _DEC_WS_187EB691_Unmapped_file_data; }
			case MX_R_CERTIFICATES : { return _DEC_WS_6EE3EFEB_Certificate_table__not_mapped_; }
			case MX_R_OVERLAY : { return _DEC_WS_5CA9E0EF_Overlay__not_mapped_; }
			default : { return _DEC_WS_BC34D941_Past_the_end_of_the_file; }
		}
	}

	/**
	 * Formats a value as hexadecimal.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns 0x followed by the digits.
	 **/
	std::wstring CPeAddressMap::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		const std::wstring wsDigits = _DEC_WS_983C37B5_0123456789ABCDEF;
		std::wstring wsRet;
		do {
			wsRet.insert( wsRet.begin(), wsDigits[size_t( _ui64Value & 0xF )] );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsRet.size() < _ui32Digits ) { wsRet.insert( wsRet.begin(), L'0' ); }
		return _DEC_WS_C041DD02_0x + wsRet;
	}

	/**
	 * Formats a description of a result as plain text.
	 *
	 * \param _rRes The result.
	 * \return Returns the lines.
	 **/
	std::wstring CPeAddressMap::ResultText( const MX_RESULT &_rRes ) const {
		std::wstring wsRet;
		const std::wstring wsDash( 1, wchar_t( 0x2014 ) );
		auto fLine = [&]( const std::wstring &_wsLabel, const std::wstring &_wsValue ) {
			wsRet += _wsLabel;
			wsRet += _DEC_WS_5F1EEC4E___;
			wsRet += _wsValue;
			wsRet.push_back( L'\r' );
			wsRet.push_back( L'\n' );
		};
		fLine( _DEC_WS_19E91DD3_Input, Format( _rRes.ui64Input, _rRes.ui8Kind ) + _DEC_WS_E1E89EA7___ + KindName( _rRes.ui8Kind ) + _DEC_WS_90B077E1__ );
		fLine( _DEC_WS_7DA1C37A_File_offset, _rRes.bOffset ? Format( _rRes.ui64Offset, MX_K_OFFSET ) : wsDash );
		fLine( _DEC_WS_7D43A818_RVA, _rRes.bRva ? Format( _rRes.ui64Rva, MX_K_RVA ) : wsDash );
		fLine( _DEC_WS_ACE3992B_VA, _rRes.bVa ? Format( _rRes.ui64Va, MX_K_VA ) : wsDash );
		fLine( _DEC_WS_A7E8EB9D_Location, RegionName( _rRes.ui8Region ) );
		if ( _rRes.sSection < m_vSections.size() ) { fLine( _DEC_WS_E2CE4373_Section, SectionLabel( _rRes.sSection ) + _DEC_WS_8A124253____ + Hex( _rRes.ui64SectionDelta, 1 ) ); }
		if ( _rRes.bField ) { fLine( _DEC_WS_2A145A53_Header_field, _rRes.wsField ); }
		for ( const auto & aF : _rRes.vContext ) { fLine( aF.wsLabel, aF.wsValue ); }
		for ( const auto & aA : _rRes.vAlternates ) {
			fLine( _DEC_WS_E69314B9_Also_mapped_at, Format( aA.ui64Rva, MX_K_RVA ) + _DEC_WS_E1E89EA7___ + (aA.sSection < m_vSections.size() ? SectionLabel( aA.sSection ) : std::wstring( _DEC_WS_F7034F85_headers )) + _DEC_WS_90B077E1__ );
		}
		for ( const auto & aN : _rRes.vNotes ) { fLine( _DEC_WS_6F8F552A_Note, aN ); }
		return wsRet;
	}

	/**
	 * Builds the table of header fields.
	 **/
	void CPeAddressMap::BuildFields() {
		const CPeObject & poPe = (*m_ppoPe);
		const uint64_t ui64Size = poPe.FileSize();
		auto fAdd = [&]( uint64_t _ui64Off, uint32_t _ui32Size, const std::wstring &_wsName ) {
			if ( !_ui32Size || _ui64Off >= ui64Size ) { return; }
			MX_FIELD fField;
			fField.ui64Offset = _ui64Off;
			fField.ui32Size = _ui32Size;
			fField.wsName = _wsName;
			m_vFields.push_back( fField );
		};
		const std::wstring wsArrow = std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' );
		{
			const std::wstring wsDos = _DEC_WS_C1831AE5_IMAGE_DOS_HEADER + wsArrow;
			const uint32_t ui32Offs[] = { 0x00, 0x02, 0x04, 0x06, 0x08, 0x0A, 0x0C, 0x0E, 0x10, 0x12, 0x14, 0x16, 0x18, 0x1A, 0x1C, 0x24, 0x26, 0x28, 0x3C };
			const uint32_t ui32Sizes[] = { 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 8, 2, 2, 20, 4 };
			const std::wstring wsNames[] = { _DEC_WS_761E182D_e_magic, _DEC_WS_A8357564_e_cblp, _DEC_WS_5489F8F8_e_cp, _DEC_WS_30AD97CA_e_crlc, _DEC_WS_51BD7857_e_cparhdr, _DEC_WS_BC20981B_e_minalloc, _DEC_WS_5A4037FA_e_maxalloc, _DEC_WS_8742BB13_e_ss, _DEC_WS_1E4BEAA9_e_sp,
				_DEC_WS_4DD779E2_e_csum, _DEC_WS_AE661072_e_ip, _DEC_WS_CD80A942_e_cs, _DEC_WS_88EC9D35_e_lfarlc, _DEC_WS_46F2AE07_e_ovno, _DEC_WS_826D138E_e_res, _DEC_WS_104FCC6F_e_oemid, _DEC_WS_D253CE7D_e_oeminfo, _DEC_WS_10577D39_e_res2, _DEC_WS_56C8A815_e_lfanew };
			for ( size_t I = 0; I < std::size( ui32Offs ); ++I ) { fAdd( poPe.DosHeaderOffset() + ui32Offs[I], ui32Sizes[I], wsDos + wsNames[I] ); }
		}
		const uint64_t ui64Pe = poPe.CoffHeaderOffset();
		if ( ui64Pe > 0x40 ) { fAdd( 0x40, uint32_t( std::min<uint64_t>( ui64Pe - 0x40, 0x100000 ) ), _DEC_WS_EAEB018A_DOS_stub ); }
		fAdd( ui64Pe, 4, _DEC_WS_E76D3FF1_PE_signature );
		{
			const std::wstring wsCoff = _DEC_WS_944E2AB0_IMAGE_FILE_HEADER + wsArrow;
			const uint32_t ui32Offs[] = { 4, 6, 8, 12, 16, 20, 22 };
			const uint32_t ui32Sizes[] = { 2, 2, 4, 4, 4, 2, 2 };
			const std::wstring wsNames[] = { _DEC_WS_DAB8E618_Machine, _DEC_WS_63A115CA_NumberOfSections, _DEC_WS_52BE8619_TimeDateStamp, _DEC_WS_1A0B4ED9_PointerToSymbolTable, _DEC_WS_5AE35422_NumberOfSymbols, _DEC_WS_C171929F_SizeOfOptionalHeader, _DEC_WS_F8F28FC8_Characteristics };
			for ( size_t I = 0; I < std::size( ui32Offs ); ++I ) { fAdd( ui64Pe + ui32Offs[I], ui32Sizes[I], wsCoff + wsNames[I] ); }
		}
		{
			const bool bIs64 = poPe.Is64() != FALSE;
			const std::wstring wsOpt = (bIs64 ? _DEC_WS_51854C4D_IMAGE_OPTIONAL_HEADER64 : _DEC_WS_C5911D3D_IMAGE_OPTIONAL_HEADER32) + wsArrow;
			const uint64_t ui64Opt = poPe.WinHeaderOffset();
			struct MX_F {
				uint32_t ui32Off;
				uint32_t ui32Size;
				std::wstring wsName;
			};
			std::vector<MX_F> vF = {
				{ 0, 2, _DEC_WS_C8C7C62A_Magic }, { 2, 1, _DEC_WS_A61E71E1_MajorLinkerVersion }, { 3, 1, _DEC_WS_943F72F8_MinorLinkerVersion }, { 4, 4, _DEC_WS_BB68F636_SizeOfCode }, { 8, 4, _DEC_WS_C0E5353E_SizeOfInitializedData },
				{ 12, 4, _DEC_WS_AC11E99C_SizeOfUninitializedData }, { 16, 4, _DEC_WS_CD01EA3A_AddressOfEntryPoint }, { 20, 4, _DEC_WS_D793A5D3_BaseOfCode },
			};
			if ( bIs64 ) { vF.push_back( { 24, 8, _DEC_WS_F7F61A55_ImageBase } ); }
			else {
				vF.push_back( { 24, 4, _DEC_WS_0D756628_BaseOfData } );
				vF.push_back( { 28, 4, _DEC_WS_F7F61A55_ImageBase } );
			}
			const std::vector<MX_F> vMid = {
				{ 32, 4, _DEC_WS_07ADF8BE_SectionAlignment }, { 36, 4, _DEC_WS_82D11DF7_FileAlignment }, { 40, 2, _DEC_WS_10871E2F_MajorOperatingSystemVersion }, { 42, 2, _DEC_WS_BE137968_MinorOperatingSystemVersion },
				{ 44, 2, _DEC_WS_7185AF2B_MajorImageVersion }, { 46, 2, _DEC_WS_88EA5507_MinorImageVersion }, { 48, 2, _DEC_WS_CF63D31C_MajorSubsystemVersion }, { 50, 2, _DEC_WS_BBD0084C_MinorSubsystemVersion },
				{ 52, 4, _DEC_WS_0BE89003_Win32VersionValue }, { 56, 4, _DEC_WS_F49FF776_SizeOfImage }, { 60, 4, _DEC_WS_97F1426A_SizeOfHeaders }, { 64, 4, _DEC_WS_1F54FB2C_CheckSum }, { 68, 2, _DEC_WS_2DC01B0D_Subsystem },
				{ 70, 2, _DEC_WS_81818514_DllCharacteristics },
			};
			vF.insert( vF.end(), vMid.begin(), vMid.end() );
			const uint32_t ui32W = bIs64 ? 8 : 4;
			uint32_t ui32At = 72;
			const std::wstring wsTail[] = { _DEC_WS_76D292D2_SizeOfStackReserve, _DEC_WS_7A6E203E_SizeOfStackCommit, _DEC_WS_F1DB2148_SizeOfHeapReserve, _DEC_WS_7B7E68AF_SizeOfHeapCommit };
			for ( const auto & aName : wsTail ) {
				vF.push_back( { ui32At, ui32W, aName } );
				ui32At += ui32W;
			}
			vF.push_back( { ui32At, 4, _DEC_WS_1B0208B4_LoaderFlags } );
			vF.push_back( { ui32At + 4, 4, _DEC_WS_5A44785A_NumberOfRvaAndSizes } );
			const uint32_t ui32OptSize = poPe.CoffHeader().SizeOfOptionalHeader;
			for ( const auto & aF : vF ) {
				if ( aF.ui32Off + aF.ui32Size <= ui32OptSize ) { fAdd( ui64Opt + aF.ui32Off, aF.ui32Size, wsOpt + aF.wsName ); }
			}
		}
		{
			const uint64_t ui64Dirs = poPe.DataDirsOffset();
			for ( uint32_t I = 0; I < poPe.NumberOfRvaAndSizes() && I < 16; ++I ) {
				const std::wstring wsDir = _DEC_WS_2C746286_IMAGE_DATA_DIRECTORY_ + std::to_wstring( I ) + _DEC_WS_3B14E8A9____ + std::wstring( CPeFormat::DirectoryName( I ) ) + _DEC_WS_90B077E1__ + wsArrow;
				fAdd( ui64Dirs + I * 8, 4, wsDir + (I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ? _DEC_WS_0BC28913_VirtualAddress__a_file_offset_ : _DEC_WS_823DF0EC_VirtualAddress) );
				fAdd( ui64Dirs + I * 8 + 4, 4, wsDir + _DEC_WS_57F28B54_Size );
			}
		}
		{
			const uint64_t ui64Sects = poPe.SectionsOffset();
			const uint32_t ui32Offs[] = { 0, 8, 12, 16, 20, 24, 28, 32, 34, 36 };
			const uint32_t ui32Sizes[] = { 8, 4, 4, 4, 4, 4, 4, 2, 2, 4 };
			const std::wstring wsNames[] = { _DEC_WS_FE11D138_Name, _DEC_WS_77BD107F_VirtualSize, _DEC_WS_823DF0EC_VirtualAddress, _DEC_WS_22B670F2_SizeOfRawData, _DEC_WS_26594F0E_PointerToRawData, _DEC_WS_DB18CB2C_PointerToRelocations,
				_DEC_WS_2A137B15_PointerToLinenumbers, _DEC_WS_308C6EB5_NumberOfRelocations, _DEC_WS_C187DE8C_NumberOfLinenumbers, _DEC_WS_F8F28FC8_Characteristics };
			for ( size_t S = 0; S < m_vSections.size() && S < 96; ++S ) {
				const std::wstring wsSect = _DEC_WS_C4A1BBD1_IMAGE_SECTION_HEADER_ + std::to_wstring( S ) + _DEC_WS_3B14E8A9____ + m_vSections[S].wsName + _DEC_WS_90B077E1__ + wsArrow;
				for ( size_t I = 0; I < std::size( ui32Offs ); ++I ) { fAdd( ui64Sects + S * 40 + ui32Offs[I], ui32Sizes[I], wsSect + wsNames[I] ); }
			}
		}
		std::sort( m_vFields.begin(), m_vFields.end(), []( const MX_FIELD &_fA, const MX_FIELD &_fB ) { return _fA.ui64Offset < _fB.ui64Offset; } );
	}

	/**
	 * Builds the named ranges, exports, and fixups.
	 **/
	void CPeAddressMap::BuildSpans() {
		const CPeObject & poPe = (*m_ppoPe);
		auto fSpan = [&]( uint64_t _ui64Start, uint64_t _ui64Size, const std::wstring &_wsLabel, const std::wstring &_wsName ) {
			if ( !_ui64Size || m_vSpans.size() >= 400000 ) { return; }
			MX_SPAN sSpan;
			sSpan.ui64Start = _ui64Start;
			sSpan.ui64Size = _ui64Size;
			sSpan.wsLabel = _wsLabel;
			sSpan.wsName = _wsName;
			m_vSpans.push_back( sSpan );
		};
		const auto & vDirs = poPe.DataDirectory();
		for ( uint32_t I = 0; I < vDirs.size() && I < 16; ++I ) {
			if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY || !vDirs[I].VirtualAddress || !vDirs[I].Size ) { continue; }
			fSpan( vDirs[I].VirtualAddress, vDirs[I].Size, _DEC_WS_03F1A221_Data_directory, std::wstring( CPeFormat::DirectoryName( I ) ) );
		}
		const uint32_t ui32Thunk = poPe.Is64() ? 8 : 4;
		const auto & vMods = poPe.ImportModules();
		for ( const auto & aM : vMods ) {
			const std::wstring wsMod = Wide( aM.sName );
			fSpan( aM.ui64DescRva, aM.bDelay ? 32 : 20, aM.bDelay ? _DEC_WS_780E3974_Delay_load_descriptor : _DEC_WS_8261DCDE_Import_descriptor, wsMod );
			if ( aM.ui32NameRva ) { fSpan( aM.ui32NameRva, aM.sName.size() + 1, _DEC_WS_77DBC6BD_Imported_DLL_name, wsMod ); }
		}
		for ( const auto & aF : poPe.ImportFunctions() ) {
			if ( aF.sModule >= vMods.size() ) { continue; }
			const std::wstring wsName = Wide( vMods[aF.sModule].sName ) + std::wstring( 1, L'!' ) + (aF.bByOrdinal ? _DEC_WS_70659EFF__ + std::to_wstring( aF.ui16Ordinal ) : Wide( aF.sName ));
			const bool bDelay = vMods[aF.sModule].bDelay;
			if ( aF.ui64AddressRva ) { fSpan( aF.ui64AddressRva, ui32Thunk, bDelay ? _DEC_WS_0C2FA503_Delay_load_IAT_slot : _DEC_WS_37EF9F1F_Import_Address_Table_slot, wsName ); }
			if ( aF.ui64LookupRva && aF.ui64LookupRva != aF.ui64AddressRva ) { fSpan( aF.ui64LookupRva, ui32Thunk, bDelay ? _DEC_WS_E509DDA8_Delay_load_name_table_slot : _DEC_WS_D95C39D5_Import_Lookup_Table_slot, wsName ); }
			if ( !aF.bByOrdinal && aF.ui64HintNameRva ) { fSpan( aF.ui64HintNameRva, std::max<size_t>( aF.vHintName.size(), aF.sName.size() + 3 ), _DEC_WS_CAEECB57_Hint_name_entry, wsName ); }
		}
		const MX_IMAGE_EXPORT_DIRECTORY * piedDir = poPe.HasExportDesc() ? poPe.ExportDescriptor() : nullptr;
		if ( piedDir ) {
			const std::wstring wsMod = Wide( poPe.ExportModuleName() );
			fSpan( piedDir->AddressOfFunctions, uint64_t( std::min<uint32_t>( piedDir->NumberOfFunctions, 0x100000 ) ) * 4, _DEC_WS_437693C8_Export_Address_Table, wsMod );
			fSpan( piedDir->AddressOfNames, uint64_t( std::min<uint32_t>( piedDir->NumberOfNames, 0x100000 ) ) * 4, _DEC_WS_5E17CA73_Export_Name_Pointer_Table, wsMod );
			fSpan( piedDir->AddressOfNameOrdinals, uint64_t( std::min<uint32_t>( piedDir->NumberOfNames, 0x100000 ) ) * 2, _DEC_WS_A8A6E9D7_Export_Ordinal_Table, wsMod );
			if ( piedDir->Name ) { fSpan( piedDir->Name, poPe.ExportModuleName().size() + 1, _DEC_WS_EF7F2DBA_Export_module_name, wsMod ); }
			const auto & vNames = poPe.ExportNames();
			for ( const auto & aN : vNames ) {
				if ( aN.bNameRead && aN.ui32NameRva ) { fSpan( aN.ui32NameRva, aN.sName.size() + 1, _DEC_WS_F204E088_Export_name_string, Wide( aN.sName ) ); }
			}
			for ( const auto & aE : poPe.ExportEntries() ) {
				if ( !aE.bRead || !aE.ui32Rva ) { continue; }
				std::wstring wsName;
				for ( uint32_t ui32N : aE.vNames ) {
					if ( ui32N < vNames.size() && vNames[ui32N].bNameRead ) {
						wsName = Wide( vNames[ui32N].sName );
						break;
					}
				}
				if ( wsName.empty() ) { wsName = _DEC_WS_70659EFF__ + std::to_wstring( uint64_t( piedDir->Base ) + aE.ui32Index ); }
				if ( aE.bForwarder ) {
					fSpan( aE.ui32Rva, aE.sForwarder.size() + 1, _DEC_WS_9E9148CE_Forwarder_string, wsName + std::wstring( 1, L' ' ) + std::wstring( 1, wchar_t( 0x2192 ) ) + std::wstring( 1, L' ' ) + Wide( aE.sForwarder ) );
					continue;
				}
				MX_EXPORT eExp;
				eExp.ui64Rva = aE.ui32Rva;
				eExp.wsName = wsName;
				m_vExports.push_back( eExp );
			}
			std::sort( m_vExports.begin(), m_vExports.end(), []( const MX_EXPORT &_eA, const MX_EXPORT &_eB ) { return _eA.ui64Rva < _eB.ui64Rva; } );
		}
		if ( vDirs.size() > MX_IMAGE_DIRECTORY_ENTRY_RESOURCE && vDirs[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress ) {
			CPeResources prRes;
			if ( prRes.Load( poPe ) ) {
				for ( const auto & aE : prRes.Entries() ) {
					if ( !aE.bInFile || !aE.ui32DataRva ) { continue; }
					const std::wstring wsName = CPeResources::TypeDisplayName( aE.idType ) + _DEC_WS_EE7E8757____ + (aE.idName.bName ? aE.idName.wsName : std::to_wstring( aE.idName.ui16Id )) +
						_DEC_WS_EE7E8757____ + std::to_wstring( aE.ui16Lang );
					fSpan( aE.ui32DataRva, aE.ui32OriginalSize, _DEC_WS_6A2F6F32_Resource_data, wsName );
				}
			}
		}
		if ( poPe.CoffHeader().PointerToSymbolTable && poPe.CoffHeader().NumberOfSymbols ) {
			CPeCoff cCoff;
			cCoff.Load( poPe );
			for ( const auto & aSym : cCoff.Symbols() ) {
				if ( !aSym.bRva || aSym.sName.empty() || aSym.sName[0] == '.' ) { continue; }
				if ( aSym.ui8Kind != CPeCoff::MX_SK_FUNCTION && aSym.ui8Kind != CPeCoff::MX_SK_DATA && aSym.ui8Kind != CPeCoff::MX_SK_STATIC ) { continue; }
				MX_EXPORT eSym;
				eSym.ui64Rva = aSym.ui32Rva;
				eSym.wsName = CPeCoff::Wide( aSym.sName );
				m_vCoffSymbols.push_back( eSym );
				if ( m_vCoffSymbols.size() >= 2000000 ) { break; }
			}
			std::stable_sort( m_vCoffSymbols.begin(), m_vCoffSymbols.end(), []( const MX_EXPORT &_eA, const MX_EXPORT &_eB ) { return _eA.ui64Rva < _eB.ui64Rva; } );
		}
		for ( const auto & aB : poPe.BaseRelocs() ) {
			if ( !aB.pibrReloc || !aB.puiOffsets ) { continue; }
			const uint64_t ui64Page = aB.pibrReloc->VirtualAddress;
			for ( uint32_t J = 0; J < aB.uiTotal && m_vFixups.size() < 4000000; ++J ) {
				const uint16_t ui16V = aB.puiOffsets[J];
				const uint8_t ui8Type = uint8_t( ui16V >> 12 );
				if ( ui8Type == 0 ) { continue; }
				MX_FIXUP fFix;
				fFix.ui64Rva = ui64Page + (ui16V & 0xFFF);
				fFix.ui8Type = ui8Type;
				fFix.ui8Width = ui8Type == 10 ? 8 : ((ui8Type == 1 || ui8Type == 2 || ui8Type == 4) ? 2 : 4);
				m_vFixups.push_back( fFix );
				if ( ui8Type == 4 ) { ++J; }
			}
		}
		std::sort( m_vFixups.begin(), m_vFixups.end(), []( const MX_FIXUP &_fA, const MX_FIXUP &_fB ) { return _fA.ui64Rva < _fB.ui64Rva; } );
	}

	/**
	 * Fills the region and the other addresses of a result from its RVA.
	 *
	 * \param _rRes The result, with ui64Rva set.
	 **/
	void CPeAddressMap::FromRva( MX_RESULT &_rRes ) const {
		const CPeObject & poPe = (*m_ppoPe);
		const uint64_t ui64Rva = _rRes.ui64Rva;
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_SECTION_MAP & smS = m_vSections[I];
			if ( ui64Rva < smS.ui64VirtStart || ui64Rva - smS.ui64VirtStart >= smS.ui64VirtSize ) { continue; }
			if ( _rRes.sSection != SIZE_MAX ) {
				_rRes.vNotes.push_back( _DEC_WS_20822180_Section_ + SectionLabel( I ) + _DEC_WS_028BBA6F__also_claims_this_RVA__overlapping_sections_make_the_mapping_ambiguous_ );
				continue;
			}
			_rRes.sSection = I;
			_rRes.ui64SectionDelta = ui64Rva - smS.ui64VirtStart;
			if ( _rRes.ui64SectionDelta < smS.ui64FileSpan ) {
				const uint64_t ui64Off = smS.ui64RawStart + _rRes.ui64SectionDelta;
				if ( ui64Off >= poPe.FileSize() ) {
					_rRes.ui8Region = MX_R_TRUNCATED;
					_rRes.vNotes.push_back( _DEC_WS_9DBD4C1D_The_section_s_raw_data_says_this_byte_is_at_file_offset_ + Format( ui64Off, MX_K_OFFSET ) + _DEC_WS_5ADD7342___which_is_past_the_end_of_the_file_ );
				}
				else {
					_rRes.ui8Region = MX_R_SECTION;
					_rRes.bOffset = true;
					_rRes.ui64Offset = ui64Off;
					if ( smS.ui64LoaderRawStart != smS.ui64RawStart ) {
						_rRes.vNotes.push_back( _DEC_WS_7C157F84_PointerToRawData_is_not_a_multiple_of_0x200__and_Windows_rounds_it_down_to_ + Format( smS.ui64LoaderRawStart, MX_K_OFFSET ) +
							_DEC_WS_FB101597____When_loaded__this_RVA_holds_the_byte_at_file_offset_ + Format( smS.ui64LoaderRawStart + _rRes.ui64SectionDelta, MX_K_OFFSET ) + _DEC_WS_0ED4E242__ );
					}
				}
			}
			else {
				_rRes.ui8Region = MX_R_ZERO_FILL;
				_rRes.vNotes.push_back( _DEC_WS_6685E7A9_This_RVA_is_inside_the_section_but_past_its_raw_data__so_it_has_no_file_offset__the_loader_fills_it_with_zeros_ );
			}
			if ( ui64Rva >= poPe.SizeOfImage() ) { _rRes.vNotes.push_back( _DEC_WS_F4AA8AD7_The_section_extends_past_SizeOfImage__so_the_loader_rejects_the_image_or_does_not_map_this_part_ ); }
		}
		if ( _rRes.sSection != SIZE_MAX ) { return; }
		if ( ui64Rva < poPe.SizeOfHeaders() ) {
			if ( ui64Rva < poPe.FileSize() ) {
				_rRes.ui8Region = MX_R_HEADERS;
				_rRes.bOffset = true;
				_rRes.ui64Offset = ui64Rva;
			}
			else { _rRes.ui8Region = MX_R_TRUNCATED; }
			return;
		}
		if ( ui64Rva < m_ui64HeaderSpan && ui64Rva < poPe.SizeOfImage() ) {
			_rRes.ui8Region = MX_R_HEADER_PADDING;
			_rRes.vNotes.push_back( _DEC_WS_84CC5006_The_header_page_is_mapped_up_to_the_section_alignment__but_only_SizeOfHeaders_bytes_come_from_the_file__the_rest_reads_as_zeros_ );
			return;
		}
		if ( ui64Rva < poPe.SizeOfImage() ) {
			_rRes.ui8Region = MX_R_IMAGE_GAP;
			_rRes.vNotes.push_back( _DEC_WS_FE9E65F3_No_section_covers_this_RVA___It_is_reserved_as_part_of_the_image__but_reading_it_causes_an_access_violation_ );
			return;
		}
		_rRes.ui8Region = MX_R_OUTSIDE_IMAGE;
		_rRes.vNotes.push_back( _DEC_WS_8C8CAF25_The_RVA_is_at_or_past_SizeOfImage_ + Format( poPe.SizeOfImage(), MX_K_RVA ) + _DEC_WS_36900633___so_it_is_not_part_of_the_mapped_image_ );
	}

	/**
	 * Fills the region and the other addresses of a result from its file offset.
	 *
	 * \param _rRes The result, with ui64Offset set.
	 **/
	void CPeAddressMap::FromOffset( MX_RESULT &_rRes ) const {
		const CPeObject & poPe = (*m_ppoPe);
		const uint64_t ui64Off = _rRes.ui64Offset;
		if ( ui64Off >= poPe.FileSize() ) {
			_rRes.ui8Region = MX_R_BEYOND_FILE;
			_rRes.vNotes.push_back( _DEC_WS_E5865F8C_The_file_is_ + std::wstring( CPeFormat::Dec( poPe.FileSize() ) ) + _DEC_WS_05CC0426__bytes_long_ );
			return;
		}
		std::vector<MX_ALTERNATE> vMaps;
		if ( ui64Off < poPe.SizeOfHeaders() ) {
			MX_ALTERNATE aHead;
			aHead.ui64Rva = ui64Off;
			vMaps.push_back( aHead );
		}
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_SECTION_MAP & smS = m_vSections[I];
			if ( smS.ui64FileSpan && ui64Off >= smS.ui64RawStart && ui64Off - smS.ui64RawStart < smS.ui64FileSpan ) {
				MX_ALTERNATE aMap;
				aMap.ui64Rva = smS.ui64VirtStart + (ui64Off - smS.ui64RawStart);
				aMap.sSection = I;
				vMaps.push_back( aMap );
			}
			else if ( smS.ui64LoaderRawStart != smS.ui64RawStart && smS.ui64FileSpan && ui64Off >= smS.ui64LoaderRawStart && ui64Off - smS.ui64LoaderRawStart < smS.ui64FileSpan ) {
				_rRes.vNotes.push_back( _DEC_WS_850E5D80_Windows_rounds_the_PointerToRawData_of_ + SectionLabel( I ) + _DEC_WS_5743C807__down_to_ + Format( smS.ui64LoaderRawStart, MX_K_OFFSET ) +
					_DEC_WS_8BEE981C___so_when_loaded_this_byte_appears_at_RVA_ + Format( smS.ui64VirtStart + (ui64Off - smS.ui64LoaderRawStart), MX_K_RVA ) + _DEC_WS_0ED4E242__ );
			}
		}
		if ( vMaps.size() ) {
			_rRes.bRva = true;
			_rRes.ui64Rva = vMaps[0].ui64Rva;
			_rRes.sSection = vMaps[0].sSection;
			_rRes.ui8Region = vMaps[0].sSection == SIZE_MAX ? uint8_t( MX_R_HEADERS ) : uint8_t( MX_R_SECTION );
			if ( _rRes.sSection != SIZE_MAX ) { _rRes.ui64SectionDelta = _rRes.ui64Rva - m_vSections[_rRes.sSection].ui64VirtStart; }
			_rRes.vAlternates.assign( vMaps.begin() + 1, vMaps.end() );
			if ( _rRes.vAlternates.size() ) { _rRes.vNotes.push_back( _DEC_WS_BE46E916_This_file_byte_is_mapped_more_than_once__the_other_RVAs_are_listed_under_Also_mapped_at_ ); }
			return;
		}
		if ( m_ui64CertSize && ui64Off >= m_ui64CertStart && ui64Off - m_ui64CertStart < m_ui64CertSize ) {
			_rRes.ui8Region = MX_R_CERTIFICATES;
			_rRes.vNotes.push_back( _DEC_WS_B588990D_The_attribute_certificate_table_is_located_by_file_offset_and_is_never_mapped_into_memory_ );
			return;
		}
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_SECTION_MAP & smS = m_vSections[I];
			if ( smS.ui64RawSize && ui64Off >= smS.ui64RawStart && ui64Off - smS.ui64RawStart < smS.ui64RawSize ) {
				_rRes.ui8Region = MX_R_RAW_UNMAPPED;
				_rRes.sSection = I;
				_rRes.ui64SectionDelta = ui64Off - smS.ui64RawStart;
				_rRes.vNotes.push_back( _DEC_WS_A9297ED2_This_byte_is_in_the_raw_data_of_ + SectionLabel( I ) + _DEC_WS_F0588B63___past_the_section_s_mapped_size__so_it_is_not_loaded_ );
				return;
			}
		}
		if ( ui64Off >= m_ui64RawEnd ) {
			_rRes.ui8Region = MX_R_OVERLAY;
			_rRes.vNotes.push_back( _DEC_WS_6D20EB84_Data_after_the_last_section_is_not_part_of_the_image__programs_that_use_it_read_their_own_file_ );
			return;
		}
		_rRes.ui8Region = MX_R_FILE_GAP;
		_rRes.vNotes.push_back( _DEC_WS_E1FB4054_No_header_or_section_covers_this_file_offset__so_it_is_not_loaded_ );
	}

	/**
	 * Adds what lies at the address to a result.
	 *
	 * \param _rRes The result.
	 **/
	void CPeAddressMap::Describe( MX_RESULT &_rRes ) const {
		const CPeObject & poPe = (*m_ppoPe);
		if ( _rRes.bOffset && m_vFields.size() ) {
			auto aIt = std::upper_bound( m_vFields.begin(), m_vFields.end(), _rRes.ui64Offset, []( uint64_t _ui64V, const MX_FIELD &_fF ) { return _ui64V < _fF.ui64Offset; } );
			size_t sBack = 0;
			while ( aIt != m_vFields.begin() && sBack++ < 4 ) {
				--aIt;
				if ( _rRes.ui64Offset - aIt->ui64Offset < aIt->ui32Size ) {
					_rRes.bField = true;
					_rRes.wsField = Plus( aIt->wsName, _rRes.ui64Offset - aIt->ui64Offset );
					_rRes.ui64FieldOffset = aIt->ui64Offset;
					_rRes.ui32FieldSize = aIt->ui32Size;
					break;
				}
			}
			if ( !_rRes.bField && _rRes.ui8Region == MX_R_HEADERS ) {
				const uint64_t ui64TableEnd = uint64_t( poPe.SectionsOffset() ) + uint64_t( m_vSections.size() ) * 40;
				if ( _rRes.ui64Offset >= ui64TableEnd ) { _rRes.vContext.push_back( { _DEC_WS_870EBF2C_Header_area, _DEC_WS_9D870BC8_Slack_after_the_section_table } ); }
			}
		}
		if ( _rRes.ui8Region == MX_R_CERTIFICATES ) { _rRes.vContext.push_back( { _DEC_WS_0B59D20D_Certificate_table, Plus( _DEC_WS_4084E552_WIN_CERTIFICATE_data, _rRes.ui64Offset - m_ui64CertStart ) } ); }
		if ( _rRes.ui8Region == MX_R_OVERLAY && poPe.OverlaySize() && _rRes.ui64Offset >= poPe.OverlayOffset() ) {
			_rRes.vContext.push_back( { _DEC_WS_76420522_Overlay, Plus( _DEC_WS_76420522_Overlay, _rRes.ui64Offset - poPe.OverlayOffset() ) } );
		}
		if ( _rRes.sSection < m_vSections.size() ) {
			const MX_SECTION_MAP & smS = m_vSections[_rRes.sSection];
			std::wstring wsAccess;
			wsAccess += (smS.ui32Characteristics & 0x40000000) ? std::wstring( 1, L'R' ) : std::wstring( 1, L'-' );
			wsAccess += (smS.ui32Characteristics & 0x80000000) ? std::wstring( 1, L'W' ) : std::wstring( 1, L'-' );
			wsAccess += (smS.ui32Characteristics & 0x20000000) ? std::wstring( 1, L'X' ) : std::wstring( 1, L'-' );
			std::wstring wsKind;
			if ( smS.ui32Characteristics & 0x00000020 ) { wsKind = _DEC_WS_77153098_code; }
			else if ( smS.ui32Characteristics & 0x00000080 ) { wsKind = _DEC_WS_4E4E4183_uninitialized_data; }
			else if ( smS.ui32Characteristics & 0x00000040 ) { wsKind = _DEC_WS_DABD9FAC_initialized_data; }
			_rRes.vContext.push_back( { _DEC_WS_01C52E62_Access, wsAccess + (wsKind.size() ? _DEC_WS_43865999___ + wsKind : std::wstring()) } );
		}
		if ( _rRes.bRva ) {
			const uint64_t ui64Rva = _rRes.ui64Rva;
			for ( const auto & aS : m_vSpans ) {
				if ( ui64Rva >= aS.ui64Start && ui64Rva - aS.ui64Start < aS.ui64Size && _rRes.vContext.size() < 24 ) {
					_rRes.vContext.push_back( { aS.wsLabel, Plus( aS.wsName, ui64Rva - aS.ui64Start ) } );
				}
			}
			const uint64_t ui64Ep = poPe.WinHeader().AddressOfEntryPoint;
			if ( ui64Ep && ui64Rva == ui64Ep ) { _rRes.vContext.push_back( { _DEC_WS_4F57A041_Entry_point, _DEC_WS_CD01EA3A_AddressOfEntryPoint } ); }
			if ( m_vExports.size() ) {
				auto aIt = std::upper_bound( m_vExports.begin(), m_vExports.end(), ui64Rva, []( uint64_t _ui64V, const MX_EXPORT &_eE ) { return _ui64V < _eE.ui64Rva; } );
				if ( aIt != m_vExports.begin() ) {
					--aIt;
					const uint64_t ui64Delta = ui64Rva - aIt->ui64Rva;
					bool bSame = ui64Delta < 0x100000;
					for ( size_t I = 0; I < m_vSections.size() && bSame; ++I ) {
						const MX_SECTION_MAP & smS = m_vSections[I];
						const bool bA = aIt->ui64Rva >= smS.ui64VirtStart && aIt->ui64Rva - smS.ui64VirtStart < smS.ui64VirtSize;
						const bool bB = ui64Rva >= smS.ui64VirtStart && ui64Rva - smS.ui64VirtStart < smS.ui64VirtSize;
						if ( bA != bB ) { bSame = false; }
					}
					if ( bSame ) { _rRes.vContext.push_back( { ui64Delta ? _DEC_WS_B7F5584B_Nearest_export : _DEC_WS_452013A2_Export, Plus( aIt->wsName, ui64Delta ) } ); }
				}
			}
			if ( m_vCoffSymbols.size() ) {
				auto aIt = std::upper_bound( m_vCoffSymbols.begin(), m_vCoffSymbols.end(), ui64Rva, []( uint64_t _ui64V, const MX_EXPORT &_eE ) { return _ui64V < _eE.ui64Rva; } );
				if ( aIt != m_vCoffSymbols.begin() ) {
					--aIt;
					const uint64_t ui64Delta = ui64Rva - aIt->ui64Rva;
					bool bSame = ui64Delta < 0x100000;
					for ( size_t I = 0; I < m_vSections.size() && bSame; ++I ) {
						const MX_SECTION_MAP & smS = m_vSections[I];
						const bool bA = aIt->ui64Rva >= smS.ui64VirtStart && aIt->ui64Rva - smS.ui64VirtStart < smS.ui64VirtSize;
						const bool bB = ui64Rva >= smS.ui64VirtStart && ui64Rva - smS.ui64VirtStart < smS.ui64VirtSize;
						if ( bA != bB ) { bSame = false; }
					}
					if ( bSame ) { _rRes.vContext.push_back( { ui64Delta ? _DEC_WS_D9D40CAF_Nearest_COFF_symbol : _DEC_WS_9B518D0E_COFF_symbol, Plus( aIt->wsName, ui64Delta ) } ); }
				}
			}
			if ( ui64Ep && ui64Rva > ui64Ep && ui64Rva - ui64Ep < 0x1000 && _rRes.sSection != SIZE_MAX ) {
				const MX_SECTION_MAP & smS = m_vSections[_rRes.sSection];
				if ( ui64Ep >= smS.ui64VirtStart && ui64Ep - smS.ui64VirtStart < smS.ui64VirtSize ) { _rRes.vContext.push_back( { _DEC_WS_43F83E1D_Near_the_entry_point, Plus( _DEC_WS_C03ED7F8_EntryPoint, ui64Rva - ui64Ep ) } ); }
			}
			if ( m_vFixups.size() ) {
				auto aIt = std::upper_bound( m_vFixups.begin(), m_vFixups.end(), ui64Rva, []( uint64_t _ui64V, const MX_FIXUP &_fF ) { return _ui64V < _fF.ui64Rva; } );
				size_t sBack = 0;
				while ( aIt != m_vFixups.begin() && sBack++ < 8 ) {
					--aIt;
					if ( ui64Rva - aIt->ui64Rva < aIt->ui8Width ) {
						std::wstring wsType;
						switch ( aIt->ui8Type ) {
							case 1 : { wsType = _DEC_WS_C79009E1_HIGH; break; }
							case 2 : { wsType = _DEC_WS_042F3A2B_LOW; break; }
							case 3 : { wsType = _DEC_WS_8DC2A876_HIGHLOW; break; }
							case 4 : { wsType = _DEC_WS_05E88E37_HIGHADJ; break; }
							case 10 : { wsType = _DEC_WS_4ADD813D_DIR64; break; }
							default : { wsType = _DEC_WS_6A93A67A_Type_ + std::to_wstring( aIt->ui8Type ); }
						}
						_rRes.vContext.push_back( { _DEC_WS_4ADBE43D_Base_relocation, wsType + _DEC_WS_FDECE2C9__fixup_at_RVA_ + Format( aIt->ui64Rva, MX_K_RVA ) + _DEC_WS_44703C2A___the_loader_patches_these_bytes_when_the_image_is_rebased } );
						break;
					}
					if ( aIt->ui64Rva + 8 < ui64Rva ) { break; }
				}
			}
			_rRes.vContext.push_back( { _DEC_WS_B438191E_Page, Format( ui64Rva & ~uint64_t( 0xFFF ), MX_K_RVA ) + _DEC_WS_8A124253____ + Hex( ui64Rva & 0xFFF, 3 ) } );
		}
		if ( m_bLowAlignment ) { _rRes.vNotes.push_back( _DEC_WS_B8B9D93F_SectionAlignment_is_below_the_page_size__so_the_loader_maps_the_file_as_is_and_RVAs_equal_file_offsets_for_the_mapped_part_ ); }
	}

	/**
	 * Finds the value of a symbol.
	 *
	 * \param _wsName The name.
	 * \param _ui8Kind The kind being parsed (never MX_K_AUTO).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the symbol exists.
	 **/
	bool CPeAddressMap::Symbol( const std::wstring &_wsName, uint8_t _ui8Kind, uint64_t &_ui64Value ) const {
		if ( !m_ppoPe ) { return false; }
		const std::wstring wsLow = LowerW( _wsName );
		if ( wsLow == _DEC_WS_D53537C8_imagebase ) {
			_ui64Value = m_ppoPe->ImageBase();
			return true;
		}
		if ( wsLow == _DEC_WS_7C7F6E39_sizeofimage ) {
			_ui64Value = m_ppoPe->SizeOfImage();
			return true;
		}
		if ( wsLow == _DEC_WS_69C3B2A0_sizeofheaders ) {
			_ui64Value = m_ppoPe->SizeOfHeaders();
			return true;
		}
		if ( wsLow == _DEC_WS_4EA2FB2C_entrypoint || wsLow == _DEC_WS_0956FC21_ep ) { return RvaAs( m_ppoPe->WinHeader().AddressOfEntryPoint, _ui8Kind, _ui64Value ); }
		for ( int iPass = 0; iPass < 2; ++iPass ) {
			for ( size_t I = 0; I < m_vSections.size(); ++I ) {
				const bool bMatch = iPass == 0 ? m_vSections[I].wsName == _wsName : LowerW( m_vSections[I].wsName ) == wsLow;
				if ( !bMatch ) { continue; }
				if ( _ui8Kind == MX_K_OFFSET ) {
					_ui64Value = m_vSections[I].ui64RawStart;
					return true;
				}
				return RvaAs( m_vSections[I].ui64VirtStart, _ui8Kind, _ui64Value );
			}
		}
		for ( int iPass = 0; iPass < 2; ++iPass ) {
			for ( const auto & aE : m_vExports ) {
				const bool bMatch = iPass == 0 ? aE.wsName == _wsName : LowerW( aE.wsName ) == wsLow;
				if ( bMatch ) { return RvaAs( aE.ui64Rva, _ui8Kind, _ui64Value ); }
			}
		}
		for ( int iPass = 0; iPass < 2; ++iPass ) {
			for ( const auto & aS : m_vCoffSymbols ) {
				const bool bMatch = iPass == 0 ? aS.wsName == _wsName : LowerW( aS.wsName ) == wsLow;
				if ( bMatch ) { return RvaAs( aS.ui64Rva, _ui8Kind, _ui64Value ); }
			}
		}
		return false;
	}

	/**
	 * Converts an RVA to the kind being parsed.
	 *
	 * \param _ui64Rva The RVA.
	 * \param _ui8Kind The kind (never MX_K_AUTO).
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the RVA has a value of that kind.
	 **/
	bool CPeAddressMap::RvaAs( uint64_t _ui64Rva, uint8_t _ui8Kind, uint64_t &_ui64Value ) const {
		switch ( _ui8Kind ) {
			case MX_K_VA : {
				if ( _ui64Rva > UINT64_MAX - m_ppoPe->ImageBase() ) { return false; }
				_ui64Value = m_ppoPe->ImageBase() + _ui64Rva;
				return true;
			}
			case MX_K_OFFSET : {
				MX_RESULT rTmp;
				rTmp.ui64Rva = _ui64Rva;
				rTmp.bRva = true;
				FromRva( rTmp );
				if ( !rTmp.bOffset ) { return false; }
				_ui64Value = rTmp.ui64Offset;
				return true;
			}
			default : {
				_ui64Value = _ui64Rva;
				return true;
			}
		}
	}

	/**
	 * Gets the name of a section.
	 *
	 * \param _sSection The section.
	 * \return Returns the name, or a placeholder.
	 **/
	std::wstring CPeAddressMap::SectionLabel( size_t _sSection ) const {
		if ( _sSection >= m_vSections.size() ) { return std::wstring(); }
		const std::wstring wsIndex = _DEC_WS_3836402A____ + std::to_wstring( _sSection + 1 ) + _DEC_WS_90B077E1__;
		return (m_vSections[_sSection].wsName.size() ? m_vSections[_sSection].wsName : std::wstring( _DEC_WS_8E01761A_Unnamed_section )) + wsIndex;
	}

	/**
	 * Formats a distance from a symbol.
	 *
	 * \param _wsName The symbol.
	 * \param _ui64Delta The distance.
	 * \return Returns the name, followed by + and the distance if it is not 0.
	 **/
	std::wstring CPeAddressMap::Plus( const std::wstring &_wsName, uint64_t _ui64Delta ) {
		if ( !_ui64Delta ) { return _wsName; }
		return _wsName + _DEC_WS_8A124253____ + Hex( _ui64Delta, 1 );
	}

	/**
	 * Converts ASCII text to a wide string.
	 *
	 * \param _sText The text.
	 * \return Returns the wide string (bytes past 0x7E become U+FFFD).
	 **/
	std::wstring CPeAddressMap::Wide( const std::string &_sText ) {
		std::wstring wsRet;
		wsRet.reserve( _sText.size() );
		for ( char cC : _sText ) {
			const uint8_t ui8C = uint8_t( cC );
			wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
		}
		return wsRet;
	}

}	// namespace mx
