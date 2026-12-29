#include "MXDisasmSearch.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <cwctype>


namespace mx {

	// == Functions.
	/**
	 * Parses a byte pattern: hexadecimal bytes (48 8B 05 or 488B05), ? or ?? for any byte, ? for any digit (4? or ?F), and quoted
	 *	text ("abc" as UTF-8, L"abc" or u"abc" as UTF-16, with \" \\ \n \r \t \0 and \xHH escapes).
	 *
	 * \param _wsText The pattern.
	 * \param _pPattern Receives the pattern.
	 * \param _wsError Receives the reason the pattern is wrong.
	 * \return Returns true if the pattern was parsed.
	 **/
	bool CDisasmSearch::ParsePattern( const std::wstring &_wsText, MX_PATTERN &_pPattern, std::wstring &_wsError ) {
		_pPattern = MX_PATTERN();
		_wsError.clear();
		try {
			auto fHex = []( wchar_t _wcC, uint8_t &_ui8V ) {
				if ( _wcC >= L'0' && _wcC <= L'9' ) { _ui8V = uint8_t( _wcC - L'0' ); return true; }
				if ( _wcC >= L'a' && _wcC <= L'f' ) { _ui8V = uint8_t( _wcC - L'a' + 10 ); return true; }
				if ( _wcC >= L'A' && _wcC <= L'F' ) { _ui8V = uint8_t( _wcC - L'A' + 10 ); return true; }
				return false;
			};
			auto fSpace = []( wchar_t _wcC ) { return _wcC == L' ' || _wcC == L'\t' || _wcC == L',' || _wcC == L'\r' || _wcC == L'\n'; };
			size_t I = 0;
			const size_t sLen = _wsText.size();
			while ( I < sLen ) {
				if ( fSpace( _wsText[I] ) ) {
					++I;
					continue;
				}
				bool bUtf16 = false;
				size_t sQuote = I;
				if ( (_wsText[I] == L'L' || _wsText[I] == L'u') && I + 1 < sLen && _wsText[I+1] == L'"' ) {
					bUtf16 = true;
					sQuote = I + 1;
				}
				if ( _wsText[sQuote] == L'"' ) {
					std::wstring wsChars;
					size_t J = sQuote + 1;
					bool bClosed = false;
					std::vector<uint8_t> vRaw;
					std::vector<bool> vIsRaw;
					while ( J < sLen ) {
						wchar_t wcC = _wsText[J];
						if ( wcC == L'"' ) {
							bClosed = true;
							++J;
							break;
						}
						if ( wcC == L'\\' && J + 1 < sLen ) {
							const wchar_t wcE = _wsText[J+1];
							J += 2;
							switch ( wcE ) {
								case L'n' : { wcC = L'\n'; break; }
								case L'r' : { wcC = L'\r'; break; }
								case L't' : { wcC = L'\t'; break; }
								case L'0' : { wcC = L'\0'; break; }
								case L'x' : {
									uint8_t ui8Hi = 0, ui8Lo = 0;
									if ( J < sLen && fHex( _wsText[J], ui8Hi ) ) {
										uint8_t ui8Value = ui8Hi;
										++J;
										if ( J < sLen && fHex( _wsText[J], ui8Lo ) ) {
											ui8Value = uint8_t( (ui8Hi << 4) | ui8Lo );
											++J;
										}
										if ( !wsChars.empty() ) {
											MX_PATTERN pTmp;
											TextPattern( wsChars, bUtf16, true, pTmp );
											for ( size_t K = 0; K < pTmp.Size(); ++K ) { _pPattern.Add( pTmp.vBytes[K] ); }
											wsChars.clear();
										}
										_pPattern.Add( ui8Value );
										if ( bUtf16 ) { _pPattern.Add( 0 ); }
										continue;
									}
									_wsError = CSecureWString( _DEC_WS_4AE8DD33__x_must_be_followed_by_a_hexadecimal_digit_ );
									return false;
								}
								default : { wcC = wcE; }
							}
							wsChars.push_back( wcC );
							continue;
						}
						wsChars.push_back( wcC );
						++J;
					}
					if ( !bClosed ) {
						_wsError = CSecureWString( _DEC_WS_EFC75DA9_Quoted_text_is_missing_its_closing_quote_ );
						return false;
					}
					if ( !wsChars.empty() ) {
						MX_PATTERN pTmp;
						TextPattern( wsChars, bUtf16, true, pTmp );
						for ( size_t K = 0; K < pTmp.Size(); ++K ) { _pPattern.Add( pTmp.vBytes[K] ); }
					}
					I = J;
					continue;
				}
				size_t J = I;
				while ( J < sLen && !fSpace( _wsText[J] ) && _wsText[J] != L'"' ) { ++J; }
				std::wstring wsTok = _wsText.substr( I, J - I );
				if ( wsTok.size() > 2 && wsTok[0] == L'0' && (wsTok[1] == L'x' || wsTok[1] == L'X') ) { wsTok.erase( 0, 2 ); }
				if ( wsTok == std::wstring( 1, L'?' ) ) { wsTok = std::wstring( 2, L'?' ); }
				if ( wsTok.size() == 1 ) { wsTok.insert( wsTok.begin(), L'0' ); }
				if ( wsTok.size() & 1 ) {
					_wsError = CSecureWString( _DEC_WS_A555F309_Each_byte_needs_two_hexadecimal_digits__ );
					_wsError += wsTok;
					return false;
				}
				for ( size_t K = 0; K < wsTok.size(); K += 2 ) {
					uint8_t ui8Value = 0, ui8Mask = 0;
					for ( size_t N = 0; N < 2; ++N ) {
						const wchar_t wcC = wsTok[K+N];
						uint8_t ui8Nibble = 0;
						ui8Value = uint8_t( ui8Value << 4 );
						ui8Mask = uint8_t( ui8Mask << 4 );
						if ( wcC == L'?' ) { continue; }
						if ( !fHex( wcC, ui8Nibble ) ) {
							_wsError = CSecureWString( _DEC_WS_2AB30A21_Not_a_hexadecimal_byte__ );
							_wsError += wsTok;
							return false;
						}
						ui8Value |= ui8Nibble;
						ui8Mask |= 0xF;
					}
					_pPattern.Add( ui8Value, ui8Mask );
				}
				I = J;
			}
			if ( !_pPattern.Size() ) {
				_wsError = CSecureWString( _DEC_WS_F1AE627F_Type_the_bytes_to_find_ );
				return false;
			}
			if ( _pPattern.Size() > MX_SL_MAX_PATTERN ) {
				_wsError = CSecureWString( _DEC_WS_7D48B6E8_The_pattern_is_too_long_ );
				return false;
			}
			bool bAny = false;
			for ( uint8_t ui8Mask : _pPattern.vMask ) { bAny = bAny || ui8Mask; }
			if ( !bAny ) {
				_wsError = CSecureWString( _DEC_WS_DDAAD9FE_The_pattern_needs_at_least_one_byte_that_is_not_a_wildcard_ );
				return false;
			}
			return true;
		}
		catch ( ... ) {
			_pPattern = MX_PATTERN();
			return false;
		}
	}

	/**
	 * Makes the pattern of text in an encoding.
	 *
	 * \param _wsText The text.
	 * \param _bUtf16 True for little-endian UTF-16, false for UTF-8.
	 * \param _bCase True if letters must match in case.
	 * \param _pPattern Receives the pattern.
	 **/
	void CDisasmSearch::TextPattern( const std::wstring &_wsText, bool _bUtf16, bool _bCase, MX_PATTERN &_pPattern ) {
		_pPattern = MX_PATTERN();
		try {
			size_t I = 0;
			while ( I < _wsText.size() && _pPattern.Size() < MX_SL_MAX_PATTERN ) {
				AppendCodePoint( _pPattern, NextCodePoint( _wsText, I ), _bUtf16, !_bCase );
			}
		}
		catch ( ... ) { _pPattern = MX_PATTERN(); }
	}

	/**
	 * Makes the byte patterns of a search (every kind but MX_SK_LISTING).
	 *
	 * \param _qQuery The search.
	 * \param _vPatterns Receives the patterns (one per encoding).
	 * \param _wsError Receives the reason the search is wrong.
	 * \return Returns true if the patterns were made.
	 **/
	bool CDisasmSearch::Compile( const MX_QUERY &_qQuery, std::vector<MX_PATTERN> &_vPatterns, std::wstring &_wsError ) {
		_vPatterns.clear();
		_wsError.clear();
		try {
			if ( _qQuery.ui8Kind == MX_SK_BYTES ) {
				MX_PATTERN pPattern;
				if ( !ParsePattern( _qQuery.wsText, pPattern, _wsError ) ) { return false; }
				_vPatterns.push_back( std::move( pPattern ) );
				return true;
			}
			if ( _qQuery.wsText.empty() ) {
				_wsError = CSecureWString( _DEC_WS_4D71F78E_Type_the_text_to_find_ );
				return false;
			}
			if ( _qQuery.ui8Kind == MX_SK_TEXT || _qQuery.ui8Kind == MX_SK_TEXT_ANY ) {
				MX_PATTERN pPattern;
				TextPattern( _qQuery.wsText, false, _qQuery.bCase, pPattern );
				if ( pPattern.Size() ) { _vPatterns.push_back( std::move( pPattern ) ); }
			}
			if ( _qQuery.ui8Kind == MX_SK_TEXT16 || _qQuery.ui8Kind == MX_SK_TEXT_ANY ) {
				MX_PATTERN pPattern;
				TextPattern( _qQuery.wsText, true, _qQuery.bCase, pPattern );
				if ( pPattern.Size() ) { _vPatterns.push_back( std::move( pPattern ) ); }
			}
			if ( _vPatterns.empty() ) {
				_wsError = CSecureWString( _DEC_WS_8F57C600_Bytes_cannot_be_searched_for_the_text_of_the_listing_ );
				return false;
			}
			return true;
		}
		catch ( ... ) {
			_vPatterns.clear();
			return false;
		}
	}

	/**
	 * Determines whether bytes match a pattern.
	 *
	 * \param _pui8Data The bytes (at least _pPattern.Size() of them).
	 * \param _pPattern The pattern.
	 * \return Returns true if the bytes match.
	 **/
	bool CDisasmSearch::Matches( const uint8_t * _pui8Data, const MX_PATTERN &_pPattern ) {
		const size_t sSize = _pPattern.Size();
		for ( size_t I = 0; I < sSize; ++I ) {
			uint8_t ui8Byte = uint8_t( _pui8Data[I] & _pPattern.vMask[I] );
			uint8_t ui8Want = _pPattern.vBytes[I];
			if ( _pPattern.vFold[I] ) {
				if ( ui8Byte >= 'A' && ui8Byte <= 'Z' ) { ui8Byte = uint8_t( ui8Byte - 'A' + 'a' ); }
				if ( ui8Want >= 'A' && ui8Want <= 'Z' ) { ui8Want = uint8_t( ui8Want - 'A' + 'a' ); }
			}
			if ( ui8Byte != ui8Want ) { return false; }
		}
		return true;
	}

	/**
	 * Finds a pattern in bytes.
	 *
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes.
	 * \param _pPattern The pattern.
	 * \param _sFrom Where to start (the first offset tried).
	 * \param _bBackward True to search toward the start.
	 * \param _pui8Readable If not nullptr, nonzero for each byte that can match (bytes that could be read).
	 * \return Returns the offset of the match, or SIZE_MAX.
	 **/
	size_t CDisasmSearch::Find( const uint8_t * _pui8Data, size_t _sSize, const MX_PATTERN &_pPattern, size_t _sFrom, bool _bBackward, const uint8_t * _pui8Readable ) {
		const size_t sLen = _pPattern.Size();
		if ( !_pui8Data || !sLen || sLen > _sSize ) { return SIZE_MAX; }
		const size_t sLast = _sSize - sLen;
		size_t sAnchor = SIZE_MAX;
		for ( size_t I = 0; I < sLen; ++I ) {
			if ( _pPattern.vMask[I] == 0xFF && !_pPattern.vFold[I] ) {
				sAnchor = I;
				break;
			}
		}
		auto fTry = [&]( size_t _sAt ) {
			if ( sAnchor != SIZE_MAX && _pui8Data[_sAt+sAnchor] != _pPattern.vBytes[sAnchor] ) { return false; }
			if ( !Matches( _pui8Data + _sAt, _pPattern ) ) { return false; }
			if ( _pui8Readable ) {
				for ( size_t I = 0; I < sLen; ++I ) {
					if ( !_pui8Readable[_sAt+I] ) { return false; }
				}
			}
			return true;
		};
		if ( _bBackward ) {
			if ( _sFrom == SIZE_MAX ) { return SIZE_MAX; }
			for ( size_t I = std::min( _sFrom, sLast ) + 1; I--; ) {
				if ( fTry( I ) ) { return I; }
			}
			return SIZE_MAX;
		}
		for ( size_t I = _sFrom; I <= sLast; ++I ) {
			if ( fTry( I ) ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds the nearest match of any of several patterns in the space being viewed, wrapping around at the end.
	 *
	 * \param _ddDoc The document.
	 * \param _vPatterns The patterns.
	 * \param _ui64From The first address tried.
	 * \param _bBackward True to search toward lower addresses.
	 * \param _hHit Receives the match.
	 * \param _bWrapped Receives true if the search wrapped around.
	 * \return Returns true if something matched.
	 **/
	bool CDisasmSearch::FindInDocument( const CDisasmDocument &_ddDoc, const std::vector<MX_PATTERN> &_vPatterns, uint64_t _ui64From, bool _bBackward, MX_HIT &_hHit, bool &_bWrapped ) {
		_bWrapped = false;
		const CDisasmAnalysis & daAnalysis = _ddDoc.Analysis();
		const std::vector<uint8_t> & vBytes = daAnalysis.Snapshot();
		const std::vector<uint8_t> & vFlags = daAnalysis.FlagBytes();
		const size_t sSize = std::min( vBytes.size(), vFlags.size() );
		if ( !sSize || _vPatterns.empty() ) { return false; }
		try {
			std::vector<uint8_t> vReadable( sSize );
			for ( size_t I = 0; I < sSize; ++I ) { vReadable[I] = uint8_t( vFlags[I] & CDisasmAnalysis::MX_F_READABLE ); }
			const uint64_t ui64Base = daAnalysis.Base();
			size_t sFrom;
			if ( _ui64From < ui64Base ) { sFrom = _bBackward ? SIZE_MAX : 0; }
			else if ( _ui64From - ui64Base >= sSize ) { sFrom = _bBackward ? sSize - 1 : sSize; }
			else { sFrom = size_t( _ui64From - ui64Base ); }
			for ( int iPass = 0; iPass < 2; ++iPass ) {
				size_t sBest = SIZE_MAX;
				size_t sBestLen = 0;
				const size_t sStart = iPass == 0 ? sFrom : (_bBackward ? sSize - 1 : 0);
				if ( !(iPass == 0 && _bBackward && sFrom == SIZE_MAX) ) {
					for ( const auto & pPattern : _vPatterns ) {
						const size_t sHit = Find( vBytes.data(), sSize, pPattern, sStart, _bBackward, vReadable.data() );
						if ( sHit == SIZE_MAX ) { continue; }
						if ( sBest == SIZE_MAX || (_bBackward ? sHit > sBest : sHit < sBest) ) {
							sBest = sHit;
							sBestLen = pPattern.Size();
						}
					}
				}
				if ( sBest != SIZE_MAX ) {
					_hHit = MX_HIT();
					_hHit.ui64Address = ui64Base + sBest;
					_hHit.ui32Size = uint32_t( sBestLen );
					_hHit.sSpace = _ddDoc.SpaceIndex();
					_bWrapped = iPass == 1;
					return true;
				}
			}
		}
		catch ( ... ) {}
		return false;
	}

	/**
	 * Lists every match of several patterns in the space being viewed.
	 *
	 * \param _ddDoc The document.
	 * \param _vPatterns The patterns.
	 * \param _sMax The most matches to list.
	 * \param _vHits Receives the matches, sorted by address.
	 * \return Returns false if there were more matches than _sMax.
	 **/
	bool CDisasmSearch::FindAllInDocument( const CDisasmDocument &_ddDoc, const std::vector<MX_PATTERN> &_vPatterns, size_t _sMax, std::vector<MX_HIT> &_vHits ) {
		_vHits.clear();
		const CDisasmAnalysis & daAnalysis = _ddDoc.Analysis();
		const std::vector<uint8_t> & vBytes = daAnalysis.Snapshot();
		const std::vector<uint8_t> & vFlags = daAnalysis.FlagBytes();
		const size_t sSize = std::min( vBytes.size(), vFlags.size() );
		if ( !sSize || _vPatterns.empty() ) { return true; }
		bool bAll = true;
		try {
			std::vector<uint8_t> vReadable( sSize );
			for ( size_t I = 0; I < sSize; ++I ) { vReadable[I] = uint8_t( vFlags[I] & CDisasmAnalysis::MX_F_READABLE ); }
			for ( const auto & pPattern : _vPatterns ) {
				size_t sAt = 0;
				while ( sAt < sSize ) {
					const size_t sHit = Find( vBytes.data(), sSize, pPattern, sAt, false, vReadable.data() );
					if ( sHit == SIZE_MAX ) { break; }
					if ( _vHits.size() >= _sMax ) {
						bAll = false;
						break;
					}
					MX_HIT hHit;
					hHit.ui64Address = daAnalysis.Base() + sHit;
					hHit.ui32Size = uint32_t( pPattern.Size() );
					hHit.sSpace = _ddDoc.SpaceIndex();
					_vHits.push_back( hHit );
					sAt = sHit + 1;
				}
			}
			std::stable_sort( _vHits.begin(), _vHits.end(), []( const MX_HIT &_hL, const MX_HIT &_hR ) { return _hL.ui64Address < _hR.ui64Address; } );
		}
		catch ( ... ) {}
		return bAll;
	}

	/**
	 * Lists every match of several patterns in a space of a source (reading the space a piece at a time).
	 *
	 * \param _dsSource The source.
	 * \param _sSpace The index of the space.
	 * \param _vPatterns The patterns.
	 * \param _sMax The most matches to list.
	 * \param _vHits The list to which to append the matches.
	 * \return Returns false if there were more matches than _sMax.
	 **/
	bool CDisasmSearch::FindAllInSpace( const CDisasmSource &_dsSource, size_t _sSpace, const std::vector<MX_PATTERN> &_vPatterns, size_t _sMax, std::vector<MX_HIT> &_vHits ) {
		CDisasmSource::MX_SPACE sSpace;
		if ( !_dsSource.Space( _sSpace, sSpace ) || !sSpace.ui64Size || _vPatterns.empty() ) { return true; }
		try {
			size_t sLongest = 0;
			for ( const auto & pPattern : _vPatterns ) { sLongest = std::max( sLongest, pPattern.Size() ); }
			if ( !sLongest ) { return true; }
			const size_t sFirstHit = _vHits.size();
			std::vector<uint8_t> vBuffer;
			uint64_t ui64Pos = 0;
			while ( ui64Pos < sSpace.ui64Size ) {
				const size_t sWant = size_t( std::min<uint64_t>( MX_SL_CHUNK + sLongest - 1, sSpace.ui64Size - ui64Pos ) );
				vBuffer.resize( sWant );
				const size_t sGot = _dsSource.Read( _sSpace, sSpace.ui64First + ui64Pos, vBuffer.data(), sWant );
				if ( !sGot ) {
					ui64Pos = (ui64Pos + 0x1000) & ~uint64_t( 0xFFF );
					continue;
				}
				for ( const auto & pPattern : _vPatterns ) {
					size_t sAt = 0;
					while ( true ) {
						const size_t sHit = Find( vBuffer.data(), sGot, pPattern, sAt, false );
						if ( sHit == SIZE_MAX ) { break; }
						if ( sHit >= MX_SL_CHUNK && sGot == sWant && ui64Pos + sGot < sSpace.ui64Size ) { break; }
						if ( _vHits.size() >= _sMax ) { return false; }
						MX_HIT hHit;
						hHit.ui64Address = sSpace.ui64First + ui64Pos + sHit;
						hHit.ui32Size = uint32_t( pPattern.Size() );
						hHit.sSpace = _sSpace;
						_vHits.push_back( hHit );
						sAt = sHit + 1;
					}
				}
				const uint64_t ui64Step = (sGot == sWant && ui64Pos + sGot < sSpace.ui64Size) ? std::min<uint64_t>( MX_SL_CHUNK, sGot ) : sGot;
				ui64Pos += std::max<uint64_t>( ui64Step, 1 );
			}
			std::stable_sort( _vHits.begin() + sFirstHit, _vHits.end(), []( const MX_HIT &_hL, const MX_HIT &_hR ) { return _hL.ui64Address < _hR.ui64Address; } );
		}
		catch ( ... ) {}
		return true;
	}

	/**
	 * Determines whether a line of the listing contains text.
	 *
	 * \param _ddDoc The document.
	 * \param _sLine The line.
	 * \param _wsText The text.
	 * \param _bCase True if letters must match in case.
	 * \return Returns true if the address, instruction, label, or comment of the line contains the text.
	 **/
	bool CDisasmSearch::LineMatches( const CDisasmDocument &_ddDoc, size_t _sLine, const std::wstring &_wsText, bool _bCase ) {
		if ( _sLine >= _ddDoc.Lines().size() || _ddDoc.Lines()[_sLine].ui8Kind == CDisasmDocument::MX_LK_SEPARATOR ) { return false; }
		try {
			CDisasmDocument::MX_LINE_TEXT ltText;
			if ( !_ddDoc.LineText( _sLine, ltText, false ) ) { return false; }
			std::wstring wsLine = ltText.wsMnemonic;
			wsLine.push_back( L' ' );
			wsLine += ltText.wsOperands;
			if ( Contains( wsLine, _wsText, _bCase ) ) { return true; }
			if ( Contains( ltText.wsComment, _wsText, _bCase ) ) { return true; }
			return Contains( ltText.wsAddress, _wsText, _bCase );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Finds the nearest line of the listing that contains text, wrapping around at the end.
	 *
	 * \param _ddDoc The document.
	 * \param _wsText The text.
	 * \param _bCase True if letters must match in case.
	 * \param _sFrom The first line tried.
	 * \param _bBackward True to search toward the start.
	 * \param _hHit Receives the match.
	 * \param _bWrapped Receives true if the search wrapped around.
	 * \return Returns true if a line matched.
	 **/
	bool CDisasmSearch::FindInListing( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sFrom, bool _bBackward, MX_HIT &_hHit, bool &_bWrapped ) {
		MX_LISTING_SCAN lsScan;
		BeginListingScan( _ddDoc, _wsText, _bCase, _sFrom, _bBackward, false, lsScan );
		StepListingScan( _ddDoc, lsScan, SIZE_MAX );
		_bWrapped = lsScan.bWrapped;
		if ( lsScan.vHits.empty() ) { return false; }
		_hHit = lsScan.vHits[0];
		return true;
	}

	/**
	 * Lists every line of the listing that contains text.
	 *
	 * \param _ddDoc The document.
	 * \param _wsText The text.
	 * \param _bCase True if letters must match in case.
	 * \param _sMax The most matches to list.
	 * \param _vHits Receives the matches, in order.
	 * \return Returns false if there were more matches than _sMax.
	 **/
	bool CDisasmSearch::FindAllInListing( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sMax, std::vector<MX_HIT> &_vHits ) {
		MX_LISTING_SCAN lsScan;
		BeginListingScan( _ddDoc, _wsText, _bCase, 0, false, true, lsScan );
		lsScan.sMax = _sMax;
		StepListingScan( _ddDoc, lsScan, SIZE_MAX );
		_vHits = std::move( lsScan.vHits );
		return !lsScan.bTruncated;
	}

	/**
	 * Starts a search of the listing that can be done a part at a time.
	 *
	 * \param _ddDoc The document.
	 * \param _wsText The text.
	 * \param _bCase True if letters must match in case.
	 * \param _sFrom The first line tried (ignored when finding every line).
	 * \param _bBackward True to search toward the start (ignored when finding every line).
	 * \param _bFindAll True to find every line, false to stop at the first.
	 * \param _lsScan Receives the search.
	 **/
	void CDisasmSearch::BeginListingScan( const CDisasmDocument &_ddDoc, const std::wstring &_wsText, bool _bCase, size_t _sFrom, bool _bBackward, bool _bFindAll, MX_LISTING_SCAN &_lsScan ) {
		_lsScan = MX_LISTING_SCAN();
		try {
			_lsScan.wsText = _wsText;
		}
		catch ( ... ) {}
		_lsScan.bCase = _bCase;
		_lsScan.bFindAll = _bFindAll;
		_lsScan.bBackward = _bFindAll ? false : _bBackward;
		_lsScan.sTotal = _ddDoc.Lines().size();
		_lsScan.bFinished = !_lsScan.sTotal || _lsScan.wsText.empty();
		if ( _lsScan.bFinished ) { return; }
		if ( _bFindAll ) {
			_lsScan.sNext = 0;
			return;
		}
		if ( _lsScan.bBackward ) {
			if ( _sFrom == SIZE_MAX || _sFrom >= _lsScan.sTotal ) {
				_lsScan.sNext = _lsScan.sTotal - 1;
				_lsScan.bWrapped = _sFrom == SIZE_MAX;
			}
			else { _lsScan.sNext = _sFrom; }
		}
		else {
			if ( _sFrom >= _lsScan.sTotal ) {
				_lsScan.sNext = 0;
				_lsScan.bWrapped = true;
			}
			else { _lsScan.sNext = _sFrom; }
		}
	}

	/**
	 * Continues a search of the listing.
	 *
	 * \param _ddDoc The document (unchanged since the search started).
	 * \param _lsScan The search.
	 * \param _sLines The most lines to read.
	 * \return Returns true once the search is done.
	 **/
	bool CDisasmSearch::StepListingScan( const CDisasmDocument &_ddDoc, MX_LISTING_SCAN &_lsScan, size_t _sLines ) {
		if ( _lsScan.bFinished ) { return true; }
		if ( _ddDoc.Lines().size() != _lsScan.sTotal ) {
			_lsScan.bFinished = true;
			return true;
		}
		try {
			for ( size_t I = 0; I < _sLines && _lsScan.sDone < _lsScan.sTotal; ++I ) {
				const size_t sLine = _lsScan.sNext;
				++_lsScan.sDone;
				if ( _lsScan.bBackward ) {
					if ( !_lsScan.sNext ) {
						_lsScan.sNext = _lsScan.sTotal - 1;
						if ( _lsScan.sDone < _lsScan.sTotal ) { _lsScan.bWrapped = true; }
					}
					else { --_lsScan.sNext; }
				}
				else if ( ++_lsScan.sNext >= _lsScan.sTotal ) {
					_lsScan.sNext = 0;
					if ( !_lsScan.bFindAll && _lsScan.sDone < _lsScan.sTotal ) { _lsScan.bWrapped = true; }
				}
				if ( !LineMatches( _ddDoc, sLine, _lsScan.wsText, _lsScan.bCase ) ) { continue; }
				if ( _lsScan.vHits.size() >= _lsScan.sMax ) {
					_lsScan.bTruncated = true;
					_lsScan.bFinished = true;
					return true;
				}
				MX_HIT hHit;
				hHit.sLine = sLine;
				hHit.ui64Address = _ddDoc.Lines()[sLine].ui64Address;
				hHit.sSpace = _ddDoc.SpaceIndex();
				_lsScan.vHits.push_back( hHit );
				if ( !_lsScan.bFindAll ) {
					_lsScan.bFinished = true;
					return true;
				}
			}
		}
		catch ( ... ) {
			_lsScan.bFinished = true;
			return true;
		}
		if ( _lsScan.sDone >= _lsScan.sTotal ) { _lsScan.bFinished = true; }
		return _lsScan.bFinished;
	}

	/**
	 * Determines whether text contains other text.
	 *
	 * \param _wsHay The text to search.
	 * \param _wsNeedle The text to find.
	 * \param _bCase True if letters must match in case.
	 * \return Returns true if _wsHay contains _wsNeedle.
	 **/
	bool CDisasmSearch::Contains( const std::wstring &_wsHay, const std::wstring &_wsNeedle, bool _bCase ) {
		if ( _wsNeedle.empty() ) { return true; }
		if ( _wsNeedle.size() > _wsHay.size() ) { return false; }
		if ( _bCase ) { return _wsHay.find( _wsNeedle ) != std::wstring::npos; }
		const size_t sLast = _wsHay.size() - _wsNeedle.size();
		const wchar_t wcFirst = Lower( _wsNeedle[0] );
		for ( size_t I = 0; I <= sLast; ++I ) {
			if ( Lower( _wsHay[I] ) != wcFirst ) { continue; }
			size_t J = 1;
			while ( J < _wsNeedle.size() && Lower( _wsHay[I+J] ) == Lower( _wsNeedle[J] ) ) { ++J; }
			if ( J == _wsNeedle.size() ) { return true; }
		}
		return false;
	}

	/**
	 * Scores how well a name matches what was typed: exact matches score highest, then prefixes, then other substrings (more if they
	 *	start a word), then the letters in order (more if they start words or follow each other).  Case is ignored.
	 *
	 * \param _wsQuery What was typed.
	 * \param _wsName The name.
	 * \return Returns the score, or a negative number if the name does not match.
	 **/
	int32_t CDisasmSearch::FuzzyScore( const std::wstring &_wsQuery, const std::wstring &_wsName ) {
		size_t sQ0 = 0, sQ1 = _wsQuery.size();
		while ( sQ0 < sQ1 && (_wsQuery[sQ0] == L' ' || _wsQuery[sQ0] == L'\t') ) { ++sQ0; }
		while ( sQ1 > sQ0 && (_wsQuery[sQ1-1] == L' ' || _wsQuery[sQ1-1] == L'\t') ) { --sQ1; }
		const size_t sQLen = sQ1 - sQ0;
		if ( !sQLen ) { return 0; }
		const size_t sNLen = _wsName.size();
		if ( sQLen > sNLen ) { return -1; }
		const int32_t i32Len = int32_t( std::min<size_t>( sNLen, 4096 ) );
		size_t sSub = std::wstring::npos;
		for ( size_t I = 0; I + sQLen <= sNLen; ++I ) {
			size_t J = 0;
			while ( J < sQLen && Lower( _wsName[I+J] ) == Lower( _wsQuery[sQ0+J] ) ) { ++J; }
			if ( J == sQLen ) {
				if ( sSub == std::wstring::npos ) { sSub = I; }
				if ( WordStart( _wsName, I ) ) {
					sSub = I;
					break;
				}
			}
		}
		if ( sSub == 0 ) { return (sQLen == sNLen ? 1000000 : 800000) - i32Len; }
		if ( sSub != std::wstring::npos ) {
			return 600000 + (WordStart( _wsName, sSub ) ? 50000 : 0) - int32_t( std::min<size_t>( sSub, 4096 ) ) * 16 - i32Len;
		}
		int32_t i32Score = 0;
		size_t sQ = sQ0;
		size_t sFirst = SIZE_MAX, sLast = 0;
		for ( size_t I = 0; I < sNLen && sQ < sQ1; ++I ) {
			if ( Lower( _wsName[I] ) != Lower( _wsQuery[sQ] ) ) { continue; }
			int32_t i32Char = 10;
			if ( sFirst != SIZE_MAX && sLast + 1 == I ) { i32Char += 15; }
			if ( WordStart( _wsName, I ) ) { i32Char += 20; }
			i32Score += i32Char;
			if ( sFirst == SIZE_MAX ) { sFirst = I; }
			sLast = I;
			++sQ;
		}
		if ( sQ < sQ1 ) { return -1; }
		return 100000 + i32Score * 4 - int32_t( std::min<size_t>( sLast - sFirst, 4096 ) ) - i32Len;
	}

	/**
	 * Lowercases a character (ASCII and the rest of the Basic Multilingual Plane).
	 *
	 * \param _wcChar The character.
	 * \return Returns the lowercase character.
	 **/
	wchar_t CDisasmSearch::Lower( wchar_t _wcChar ) {
		if ( _wcChar >= L'A' && _wcChar <= L'Z' ) { return wchar_t( _wcChar - L'A' + L'a' ); }
		if ( _wcChar < 0x80 ) { return _wcChar; }
		return wchar_t( std::towlower( std::wint_t( _wcChar ) ) );
	}

	/**
	 * Determines whether a character of a name starts a word (it follows _ . @ ? $ : or a space, is an uppercase letter after a
	 *	lowercase letter, or is a digit after a letter).
	 *
	 * \param _wsName The name.
	 * \param _sIndex The index of the character.
	 * \return Returns true if the character starts a word.
	 **/
	bool CDisasmSearch::WordStart( const std::wstring &_wsName, size_t _sIndex ) {
		if ( _sIndex == 0 ) { return true; }
		if ( _sIndex >= _wsName.size() ) { return false; }
		const wchar_t wcPrev = _wsName[_sIndex-1], wcThis = _wsName[_sIndex];
		if ( wcPrev == L'_' || wcPrev == L'.' || wcPrev == L'@' || wcPrev == L'?' || wcPrev == L'$' || wcPrev == L':' || wcPrev == L' ' || wcPrev == L'!' ) { return true; }
		const bool bPrevLower = wcPrev >= L'a' && wcPrev <= L'z';
		const bool bPrevAlpha = bPrevLower || (wcPrev >= L'A' && wcPrev <= L'Z');
		if ( bPrevLower && wcThis >= L'A' && wcThis <= L'Z' ) { return true; }
		return bPrevAlpha && wcThis >= L'0' && wcThis <= L'9';
	}

	/**
	 * Gets the next code point of text (joining UTF-16 surrogate pairs).
	 *
	 * \param _wsText The text.
	 * \param _sIndex The index of the next character; advanced past the code point.
	 * \return Returns the code point.
	 **/
	uint32_t CDisasmSearch::NextCodePoint( const std::wstring &_wsText, size_t &_sIndex ) {
		if ( _sIndex >= _wsText.size() ) { return 0; }
		uint32_t ui32Code = uint32_t( _wsText[_sIndex++] );
		if ( ui32Code >= 0xD800 && ui32Code <= 0xDBFF && _sIndex < _wsText.size() ) {
			const uint32_t ui32Low = uint32_t( _wsText[_sIndex] );
			if ( ui32Low >= 0xDC00 && ui32Low <= 0xDFFF ) {
				++_sIndex;
				ui32Code = 0x10000 + ((ui32Code - 0xD800) << 10) + (ui32Low - 0xDC00);
			}
		}
		if ( ui32Code > 0x10FFFF ) { ui32Code = 0xFFFD; }
		return ui32Code;
	}

	/**
	 * Appends the bytes of a code point to a pattern.
	 *
	 * \param _pPattern The pattern.
	 * \param _ui32Code The code point.
	 * \param _bUtf16 True for little-endian UTF-16, false for UTF-8.
	 * \param _bFold True if letters match either case.
	 **/
	void CDisasmSearch::AppendCodePoint( MX_PATTERN &_pPattern, uint32_t _ui32Code, bool _bUtf16, bool _bFold ) {
		const bool bLetter = (_ui32Code >= 'A' && _ui32Code <= 'Z') || (_ui32Code >= 'a' && _ui32Code <= 'z');
		if ( _bUtf16 ) {
			auto fUnit = [&]( uint32_t _ui32Unit, bool _bFoldLow ) {
				_pPattern.Add( uint8_t( _ui32Unit ), 0xFF, _bFoldLow );
				_pPattern.Add( uint8_t( _ui32Unit >> 8 ) );
			};
			if ( _ui32Code >= 0x10000 ) {
				const uint32_t ui32V = _ui32Code - 0x10000;
				fUnit( 0xD800 + (ui32V >> 10), false );
				fUnit( 0xDC00 + (ui32V & 0x3FF), false );
			}
			else { fUnit( _ui32Code, _bFold && bLetter ); }
			return;
		}
		if ( _ui32Code < 0x80 ) {
			_pPattern.Add( uint8_t( _ui32Code ), 0xFF, _bFold && bLetter );
		}
		else if ( _ui32Code < 0x800 ) {
			_pPattern.Add( uint8_t( 0xC0 | (_ui32Code >> 6) ) );
			_pPattern.Add( uint8_t( 0x80 | (_ui32Code & 0x3F) ) );
		}
		else if ( _ui32Code < 0x10000 ) {
			_pPattern.Add( uint8_t( 0xE0 | (_ui32Code >> 12) ) );
			_pPattern.Add( uint8_t( 0x80 | ((_ui32Code >> 6) & 0x3F) ) );
			_pPattern.Add( uint8_t( 0x80 | (_ui32Code & 0x3F) ) );
		}
		else {
			_pPattern.Add( uint8_t( 0xF0 | (_ui32Code >> 18) ) );
			_pPattern.Add( uint8_t( 0x80 | ((_ui32Code >> 12) & 0x3F) ) );
			_pPattern.Add( uint8_t( 0x80 | ((_ui32Code >> 6) & 0x3F) ) );
			_pPattern.Add( uint8_t( 0x80 | (_ui32Code & 0x3F) ) );
		}
	}

}	// namespace mx
