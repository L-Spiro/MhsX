#include "MXFindStrings.h"
#include "../Strings/MXStringDecoder.h"
#include "../Strings/MXStringMacros.h"

#include <algorithm>


namespace mx {

	// == Functions.
	/**
	 * Prepares a search: decides which characters are matched.
	 *
	 * \param _pParms The settings.
	 * \param _swsError Receives a description of the problem on failure.
	 * \return Returns true if the search can be done.
	 **/
	bool CFindStrings::Prepare( const MX_PARMS &_pParms, CSecureWString &_swsError ) {
		try {
			if ( !_pParms.ui32MinLen ) {
				_swsError = _DEC_WS_0C7DE495_The_minimum_string_length_must_be_at_least_1_;
				return false;
			}
			const bool bCustom = _pParms.bCustom && _pParms.swsCustom.size();
			if ( !_pParms.bLetters && !_pParms.bNumbers && !_pParms.bUnderscores && !_pParms.bSymbols && !_pParms.bIntlLetters &&
				!_pParms.bIntlNumbers && !_pParms.bSpaces && !_pParms.bLinefeeds && !bCustom ) {
				_swsError = _DEC_WS_D6E799C5_Choose_at_least_one_kind_of_character_to_match_;
				return false;
			}
			m_ui32MinLen = _pParms.ui32MinLen;
			m_bRequireNull = _pParms.bRequireNull;
			m_bAstral = _pParms.bIntlLetters;

			std::vector<wchar_t> vChars( 0x10000 );
			std::vector<WORD> vTypes( 0x10000 );
			for ( size_t I = 0; I < vChars.size(); ++I ) { vChars[I] = wchar_t( I ); }
			const bool bTypes = (_pParms.bIntlLetters || _pParms.bIntlNumbers) &&
				::GetStringTypeW( CT_CTYPE1, vChars.data(), int( vChars.size() ), vTypes.data() ) != FALSE;

			m_vBmp.assign( 0x10000, 0 );
			for ( uint32_t I = 1; I < 0x10000; ++I ) {
				bool bMatch = false;
				if ( I == L'\r' || I == L'\n' ) { bMatch = _pParms.bLinefeeds; }
				else if ( I == L' ' || I == L'\t' ) { bMatch = _pParms.bSpaces; }
				else if ( (I >= L'A' && I <= L'Z') || (I >= L'a' && I <= L'z') ) { bMatch = _pParms.bLetters; }
				else if ( I >= L'0' && I <= L'9' ) { bMatch = _pParms.bNumbers; }
				else if ( I == L'_' ) { bMatch = _pParms.bUnderscores; }
				else if ( I >= 0x21 && I <= 0x7E ) { bMatch = _pParms.bSymbols; }
				else if ( I >= 0x80 && (I < 0xD800 || I > 0xDFFF) && bTypes ) {
					bMatch = (_pParms.bIntlLetters && (vTypes[I] & C1_ALPHA)) || (_pParms.bIntlNumbers && (vTypes[I] & C1_DIGIT));
				}
				m_vBmp[I] = bMatch ? 1 : 0;
			}
			if ( bCustom ) {
				for ( wchar_t wcThis : _pParms.swsCustom ) {
					if ( wcThis && (wcThis < 0xD800 || wcThis > 0xDFFF) ) { m_vBmp[size_t( wcThis )] = 1; }
				}
			}

			m_vAnsi.assign( 0x100, 0 );
			for ( uint32_t I = 1; I < 0x100; ++I ) {
				wchar_t wcChar = wchar_t( I );
				if ( I >= 0x80 ) {
					const char cByte = char( I );
					if ( ::MultiByteToWideChar( 1252, MB_ERR_INVALID_CHARS, &cByte, 1, &wcChar, 1 ) != 1 ) { continue; }
				}
				m_vAnsi[I] = m_vBmp[size_t( wcChar )];
			}
			return true;
		}
		catch ( ... ) {
			_swsError = _DEC_WS_F39F91A5_Out_of_memory_;
			return false;
		}
	}

	/**
	 * Finds every string in a range.
	 *
	 * \param _eEncoding How the characters are stored.
	 * \param _rReader Reads the data.
	 * \param _ui64RangeStart The start of the range searched.
	 * \param _ui64RangeEnd The end of the range searched.
	 * \param _ui64Limit The most strings to find (0 = no limit).
	 * \param _vMatches Receives the strings, in order of address.
	 * \param _bTooMany Receives true if the limit was reached.
	 * \param _pProgress Optional progress callback.
	 * \return Returns false if the search was stopped, data could not be read, or memory ran out.
	 **/
	bool CFindStrings::Find( MX_ENCODING _eEncoding, const CHexFind::CReader &_rReader, uint64_t _ui64RangeStart, uint64_t _ui64RangeEnd,
		uint64_t _ui64Limit, std::vector<CHexFind::MX_FIND_MATCH> &_vMatches, bool &_bTooMany, const CHexFind::CProgress &_pProgress ) {
		_vMatches.clear();
		_bTooMany = false;
		if ( m_vBmp.size() != 0x10000 || m_vAnsi.size() != 0x100 ) { return false; }
		if ( _ui64RangeEnd <= _ui64RangeStart ) { return true; }
		const bool bUtf16 = _eEncoding == MX_E_UTF16LE || _eEncoding == MX_E_UTF16BE;
		if ( !bUtf16 ) {
			return FindPass( _eEncoding, _rReader, _ui64RangeStart, _ui64RangeEnd, _ui64Limit, _vMatches, _bTooMany, _pProgress, 0.0, 1.0 );
		}
		if ( !FindPass( _eEncoding, _rReader, _ui64RangeStart, _ui64RangeEnd, _ui64Limit, _vMatches, _bTooMany, _pProgress, 0.0, 0.5 ) ) { return false; }
		if ( _bTooMany || _ui64RangeEnd - _ui64RangeStart < 2 ) { return true; }
		try {
			std::vector<CHexFind::MX_FIND_MATCH> vOdd;
			const uint64_t ui64Left = _ui64Limit ? (_ui64Limit - std::min<uint64_t>( _ui64Limit, _vMatches.size() )) : 0;
			if ( _ui64Limit && !ui64Left ) {
				_bTooMany = true;
				return true;
			}
			if ( !FindPass( _eEncoding, _rReader, _ui64RangeStart + 1, _ui64RangeEnd, ui64Left, vOdd, _bTooMany, _pProgress, 0.5, 0.5 ) ) { return false; }
			if ( vOdd.size() ) {
				const size_t sEven = _vMatches.size();
				_vMatches.insert( _vMatches.end(), vOdd.begin(), vOdd.end() );
				std::inplace_merge( _vMatches.begin(), _vMatches.begin() + sEven, _vMatches.end(),
					[]( const CHexFind::MX_FIND_MATCH &_fmA, const CHexFind::MX_FIND_MATCH &_fmB ) { return _fmA.ui64Addr < _fmB.ui64Addr; } );
			}
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the name of a kind of string (as shown in the String Type list).
	 *
	 * \param _stType The kind of string.
	 * \return Returns the name.
	 **/
	CSecureWString CFindStrings::TypeName( MX_STRING_TYPE _stType ) {
		switch ( _stType ) {
			case MX_ST_ASCII : { return _DEC_WS_266E1849_ASCII; }
			case MX_ST_UTF8 : { return _DEC_WS_0E813C50_UTF_8; }
			case MX_ST_UNICODE : { return _DEC_WS_1C0C8DFC_Unicode; }
			case MX_ST_ASCII_UNICODE : { return _DEC_WS_C333E7D5_ASCII_and_Unicode; }
			default : { return CSecureWString(); }
		}
	}

	/**
	 * Converts the bytes of a string to text (for the Find Results).  Control characters become spaces.
	 *
	 * \param _eEncoding How the characters are stored.
	 * \param _vBytes The bytes.
	 * \param _wsText Receives the text.
	 **/
	void CFindStrings::Decode( MX_ENCODING _eEncoding, const std::vector<uint8_t> &_vBytes, std::wstring &_wsText ) {
		_wsText.clear();
		try {
			switch ( _eEncoding ) {
				case MX_E_UTF16LE : {}								MX_FALLTHROUGH
				case MX_E_UTF16BE : {
					for ( size_t I = 0; I + 1 < _vBytes.size(); I += 2 ) {
						const wchar_t wcThis = (_eEncoding == MX_E_UTF16LE) ?
							wchar_t( _vBytes[I] | (_vBytes[I+1] << 8) ) :
							wchar_t( (_vBytes[I] << 8) | _vBytes[I+1] );
						_wsText.push_back( wcThis );
					}
					break;
				}
				default : {
					if ( _vBytes.empty() ) { break; }
					const UINT uiCodePage = (_eEncoding == MX_E_UTF8) ? CP_UTF8 : 1252;
					const int iLen = ::MultiByteToWideChar( uiCodePage, 0, reinterpret_cast<LPCCH>(_vBytes.data()), int( _vBytes.size() ), nullptr, 0 );
					if ( iLen <= 0 ) { break; }
					_wsText.resize( size_t( iLen ) );
					::MultiByteToWideChar( uiCodePage, 0, reinterpret_cast<LPCCH>(_vBytes.data()), int( _vBytes.size() ), _wsText.data(), iLen );
				}
			}
			for ( auto & wcThis : _wsText ) {
				if ( wcThis < L' ' || wcThis == 0x7F ) { wcThis = L' '; }
			}
		}
		catch ( ... ) { _wsText.clear(); }
	}

	/**
	 * Reads one character.
	 *
	 * \param _eEncoding How the characters are stored.
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes available.
	 * \param _c32Char Receives the character.
	 * \param _sLen Receives the number of bytes the character uses (at least 1).
	 * \return Returns true if the bytes are a valid character; false if they are not or if more bytes are needed (_sLen is then 0).
	 **/
	bool CFindStrings::DecodeChar( MX_ENCODING _eEncoding, const uint8_t * _pui8Data, size_t _sSize, char32_t &_c32Char, size_t &_sLen ) const {
		_sLen = 0;
		if ( !_sSize ) { return false; }
		switch ( _eEncoding ) {
			case MX_E_ANSI : {
				_c32Char = _pui8Data[0];
				_sLen = 1;
				return true;
			}
			case MX_E_UTF8 : {
				const uint8_t ui8Lead = _pui8Data[0];
				if ( ui8Lead < 0x80 ) {
					_c32Char = ui8Lead;
					_sLen = 1;
					return true;
				}
				size_t sNeed;
				char32_t c32Min;
				if ( (ui8Lead & 0xE0) == 0xC0 ) { sNeed = 2; c32Min = 0x80; _c32Char = ui8Lead & 0x1F; }
				else if ( (ui8Lead & 0xF0) == 0xE0 ) { sNeed = 3; c32Min = 0x800; _c32Char = ui8Lead & 0x0F; }
				else if ( (ui8Lead & 0xF8) == 0xF0 ) { sNeed = 4; c32Min = 0x10000; _c32Char = ui8Lead & 0x07; }
				else {
					_sLen = 1;
					return false;
				}
				if ( _sSize < sNeed ) { return false; }
				for ( size_t I = 1; I < sNeed; ++I ) {
					if ( (_pui8Data[I] & 0xC0) != 0x80 ) {
						_sLen = 1;
						return false;
					}
					_c32Char = (_c32Char << 6) | (_pui8Data[I] & 0x3F);
				}
				_sLen = sNeed;
				if ( _c32Char < c32Min || _c32Char > 0x10FFFF || (_c32Char >= 0xD800 && _c32Char <= 0xDFFF) ) {
					_sLen = 1;
					return false;
				}
				return true;
			}
			default : {
				if ( _sSize < 2 ) { return false; }
				const bool bLe = _eEncoding == MX_E_UTF16LE;
				auto fUnit = [&]( size_t _sOff ) -> char32_t {
					return bLe ? char32_t( _pui8Data[_sOff] | (_pui8Data[_sOff+1] << 8) ) : char32_t( (_pui8Data[_sOff] << 8) | _pui8Data[_sOff+1] );
				};
				const char32_t c32Unit = fUnit( 0 );
				_sLen = 2;
				if ( c32Unit >= 0xDC00 && c32Unit <= 0xDFFF ) { return false; }
				if ( c32Unit >= 0xD800 && c32Unit <= 0xDBFF ) {
					if ( _sSize < 4 ) {
						_sLen = 0;
						return false;
					}
					const char32_t c32Low = fUnit( 2 );
					if ( c32Low < 0xDC00 || c32Low > 0xDFFF ) { return false; }
					_c32Char = 0x10000 + ((c32Unit - 0xD800) << 10) + (c32Low - 0xDC00);
					_sLen = 4;
					return true;
				}
				_c32Char = c32Unit;
				return true;
			}
		}
	}

	/**
	 * Finds every string in a range, starting at a given address (UTF-16 is searched once at even and once at odd addresses).
	 *
	 * \param _eEncoding How the characters are stored.
	 * \param _rReader Reads the data.
	 * \param _ui64From The address where reading starts.
	 * \param _ui64RangeEnd The end of the range searched.
	 * \param _ui64Limit The most strings to find (0 = no limit).
	 * \param _vMatches Receives the strings.
	 * \param _bTooMany Receives true if the limit was reached.
	 * \param _pProgress Optional progress callback.
	 * \param _dProgressBase The progress at the start of this pass.
	 * \param _dProgressScale The share of the progress this pass covers.
	 * \return Returns false if the search was stopped, data could not be read, or memory ran out.
	 **/
	bool CFindStrings::FindPass( MX_ENCODING _eEncoding, const CHexFind::CReader &_rReader, uint64_t _ui64From, uint64_t _ui64RangeEnd,
		uint64_t _ui64Limit, std::vector<CHexFind::MX_FIND_MATCH> &_vMatches, bool &_bTooMany, const CHexFind::CProgress &_pProgress,
		double _dProgressBase, double _dProgressScale ) {
		constexpr size_t sChunk = 4 * 1024 * 1024;
		constexpr size_t sLookAhead = 4;
		const uint64_t ui64Total = _ui64RangeEnd - _ui64From;
		bool bInRun = false;
		uint64_t ui64RunStart = 0, ui64RunEnd = 0, ui64RunChars = 0;
		auto fEndRun = [&]( bool _bNull ) -> bool {
			bool bKeep = true;
			if ( bInRun && ui64RunChars >= m_ui32MinLen && (!m_bRequireNull || _bNull) ) {
				CHexFind::MX_FIND_MATCH fmMatch;
				fmMatch.ui64Addr = ui64RunStart;
				fmMatch.ui64Size = ui64RunEnd - ui64RunStart;
				_vMatches.push_back( fmMatch );
				if ( _ui64Limit && _vMatches.size() >= _ui64Limit ) {
					_bTooMany = true;
					bKeep = false;
				}
			}
			bInRun = false;
			ui64RunChars = 0;
			return bKeep;
		};
		try {
			std::vector<uint8_t> vBuffer;
			const char32_t c32Bad = 0xFFFFFFFF;
			uint64_t ui64Pos = _ui64From;
			while ( ui64Pos < _ui64RangeEnd ) {
				const uint64_t ui64Left = _ui64RangeEnd - ui64Pos;
				const size_t sThis = size_t( std::min<uint64_t>( ui64Left, sChunk ) );
				const size_t sRead = size_t( std::min<uint64_t>( ui64Left, sThis + sLookAhead ) );
				if ( !_rReader( ui64Pos, sRead, vBuffer ) || vBuffer.size() < sRead ) { return false; }
				const bool bLast = ui64Left <= sChunk;
				const size_t sStop = bLast ? sRead : sThis;
				size_t I = 0;
				while ( I < sStop ) {
					char32_t c32Char = c32Bad;
					size_t sLen = 0;
					const bool bValid = DecodeChar( _eEncoding, vBuffer.data() + I, sRead - I, c32Char, sLen );
					if ( !sLen ) {
						if ( !bLast ) { break; }
						I = sRead;
						break;
					}
					if ( bValid && (_eEncoding == MX_E_ANSI ? (m_vAnsi[size_t( c32Char )] != 0) : Matches( c32Char )) ) {
						if ( !bInRun ) {
							bInRun = true;
							ui64RunStart = ui64Pos + I;
							ui64RunChars = 0;
						}
						++ui64RunChars;
						ui64RunEnd = ui64Pos + I + sLen;
					}
					else if ( !fEndRun( bValid && c32Char == 0 ) ) { return true; }
					I += sLen;
				}
				if ( !I ) { break; }
				ui64Pos += I;
				if ( _pProgress && !_pProgress( _dProgressBase + _dProgressScale * (double( ui64Pos - _ui64From ) / double( ui64Total )) ) ) { return false; }
			}
			fEndRun( false );
			return true;
		}
		catch ( ... ) { return false; }
	}

}	// namespace mx
