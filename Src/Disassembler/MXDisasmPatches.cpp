#include "MXDisasmPatches.h"

#include <algorithm>


namespace mx {

	namespace {

		/**
		 * Appends a number in hexadecimal.
		 *
		 * \param _swsDst The text to add to.
		 * \param _ui64Value The number.
		 * \param _ui32Digits The number of digits.
		 **/
		void AppendHexDigits( CSecureWString &_swsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) {
			for ( uint32_t I = _ui32Digits; I-- > 0; ) {
				const uint32_t ui32D = uint32_t( (_ui64Value >> (I * 4)) & 0xF );
				_swsDst.push_back( wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) ) );
			}
		}

		/**
		 * Reads a hexadecimal digit.
		 *
		 * \param _wcChar The character.
		 * \return Returns the value of the digit, or -1.
		 **/
		int32_t HexDigit( wchar_t _wcChar ) {
			if ( _wcChar >= L'0' && _wcChar <= L'9' ) { return int32_t( _wcChar - L'0' ); }
			if ( _wcChar >= L'a' && _wcChar <= L'f' ) { return int32_t( _wcChar - L'a' + 10 ); }
			if ( _wcChar >= L'A' && _wcChar <= L'F' ) { return int32_t( _wcChar - L'A' + 10 ); }
			return -1;
		}

	}	// namespace

	// == Functions.
	/**
	 * Forgets every change.
	 **/
	void CDisasmPatches::Clear() {
		m_vPatches.clear();
	}

	/**
	 * Finds a change by its ID.
	 *
	 * \param _ui32Id The ID.
	 * \return Returns the index of the change, or SIZE_MAX.
	 **/
	size_t CDisasmPatches::Find( uint32_t _ui32Id ) const {
		for ( size_t I = 0; I < m_vPatches.size(); ++I ) {
			if ( m_vPatches[I].ui32Id == _ui32Id ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Records a change.  It merges with the changes it overlaps (keeping their original bytes), and is dropped if every byte is back
	 *	to the original.
	 *
	 * \param _pPatch The change (its ID is assigned).
	 * \return Returns the ID of the change that now holds the bytes, or 0 if nothing is left.
	 **/
	uint32_t CDisasmPatches::Record( const MX_PATCH &_pPatch ) {
		if ( _pPatch.vPatched.empty() || _pPatch.vPatched.size() != _pPatch.vOriginal.size() || _pPatch.ui8Target == CDisasmSource::MX_PT_NONE ) { return 0; }
		const uint64_t ui64Lo = _pPatch.Key(), ui64Hi = ui64Lo + _pPatch.vPatched.size();
		if ( ui64Hi < ui64Lo ) { return 0; }
		std::vector<size_t> vOverlaps;
		uint64_t ui64ULo = ui64Lo, ui64UHi = ui64Hi;
		for ( size_t I = 0; I < m_vPatches.size(); ++I ) {
			const MX_PATCH & pOld = m_vPatches[I];
			if ( !pOld.SamePlace( _pPatch ) ) { continue; }
			const uint64_t ui64OLo = pOld.Key(), ui64OHi = ui64OLo + pOld.vPatched.size();
			if ( ui64OHi <= ui64Lo || ui64OLo >= ui64Hi ) { continue; }
			vOverlaps.push_back( I );
			ui64ULo = std::min( ui64ULo, ui64OLo );
			ui64UHi = std::max( ui64UHi, ui64OHi );
		}
		MX_PATCH pMerged = _pPatch;
		if ( !vOverlaps.empty() ) {
			const size_t sSize = size_t( ui64UHi - ui64ULo );
			pMerged.vOriginal.assign( sSize, 0 );
			pMerged.vPatched.assign( sSize, 0 );
			std::vector<uint8_t> vHave( sSize, 0 );
			CSecureWString swsTexts;
			bool bFirstFound = false;
			for ( size_t sIdx : vOverlaps ) {
				const MX_PATCH & pOld = m_vPatches[sIdx];
				const size_t sBase = size_t( pOld.Key() - ui64ULo );
				for ( size_t J = 0; J < pOld.vPatched.size(); ++J ) {
					pMerged.vOriginal[sBase+J] = pOld.vOriginal[J];
					pMerged.vPatched[sBase+J] = pOld.vPatched[J];
					vHave[sBase+J] = 1;
				}
				if ( pOld.Key() == ui64ULo ) {
					pMerged.ui64Address = pOld.ui64Address;
					pMerged.ui64Offset = pOld.ui64Offset;
					bFirstFound = true;
				}
				if ( !pOld.swsText.empty() ) {
					if ( !swsTexts.empty() ) {
						swsTexts.push_back( L';' );
						swsTexts.push_back( L' ' );
					}
					swsTexts += pOld.swsText;
				}
			}
			const size_t sNew = size_t( ui64Lo - ui64ULo );
			for ( size_t J = 0; J < _pPatch.vPatched.size(); ++J ) {
				if ( !vHave[sNew+J] ) { pMerged.vOriginal[sNew+J] = _pPatch.vOriginal[J]; }
				pMerged.vPatched[sNew+J] = _pPatch.vPatched[J];
			}
			if ( !bFirstFound ) {
				pMerged.ui64Address = _pPatch.ui64Address - sNew;
				if ( _pPatch.ui8Target == CDisasmSource::MX_PT_FILE ) { pMerged.ui64Offset = ui64ULo; }
			}
			if ( !(ui64Lo <= ui64ULo && ui64Hi >= ui64UHi) && !_pPatch.swsText.empty() ) {
				if ( !swsTexts.empty() ) {
					swsTexts.push_back( L';' );
					swsTexts.push_back( L' ' );
				}
				swsTexts += _pPatch.swsText;
				pMerged.swsText = swsTexts;
			}
			for ( size_t I = vOverlaps.size(); I-- > 0; ) { m_vPatches.erase( m_vPatches.begin() + vOverlaps[I] ); }
		}
		if ( pMerged.vOriginal == pMerged.vPatched ) {
			Sort();
			return 0;
		}
		if ( m_vPatches.size() >= MX_L_MAX_PATCHES ) { return 0; }
		pMerged.ui32Id = m_ui32NextId++;
		if ( !m_ui32NextId ) { m_ui32NextId = 1; }
		m_vPatches.push_back( pMerged );
		Sort();
		return pMerged.ui32Id;
	}

	/**
	 * Forgets a change.
	 *
	 * \param _ui32Id The ID.
	 * \return Returns true if the change existed.
	 **/
	bool CDisasmPatches::Remove( uint32_t _ui32Id ) {
		const size_t sIdx = Find( _ui32Id );
		if ( sIdx == SIZE_MAX ) { return false; }
		m_vPatches.erase( m_vPatches.begin() + sIdx );
		return true;
	}

	/**
	 * Determines whether any byte of a range is changed.
	 *
	 * \param _pPlace A change whose target, region, and space say where to look.
	 * \param _ui64Key The file offset or address of the first byte.
	 * \param _ui64Size The number of bytes.
	 * \return Returns true if a byte of the range is changed.
	 **/
	bool CDisasmPatches::Covers( const MX_PATCH &_pPlace, uint64_t _ui64Key, uint64_t _ui64Size ) const {
		for ( const auto & pPatch : m_vPatches ) {
			if ( !pPatch.SamePlace( _pPlace ) ) { continue; }
			const uint64_t ui64Lo = pPatch.Key(), ui64Hi = ui64Lo + pPatch.vPatched.size();
			if ( ui64Hi <= _ui64Key || ui64Lo >= _ui64Key + _ui64Size ) { continue; }
			for ( uint64_t K = std::max( ui64Lo, _ui64Key ); K < std::min( ui64Hi, _ui64Key + _ui64Size ); ++K ) {
				if ( pPatch.vPatched[size_t( K - ui64Lo )] != pPatch.vOriginal[size_t( K - ui64Lo )] ) { return true; }
			}
		}
		return false;
	}

	/**
	 * Gets the original byte at a key, if it is changed.
	 *
	 * \param _pPlace A change whose target, region, and space say where to look.
	 * \param _ui64Key The file offset or address.
	 * \param _ui8Original Receives the original byte.
	 * \return Returns true if the byte is changed.
	 **/
	bool CDisasmPatches::Original( const MX_PATCH &_pPlace, uint64_t _ui64Key, uint8_t &_ui8Original ) const {
		for ( const auto & pPatch : m_vPatches ) {
			if ( !pPatch.SamePlace( _pPlace ) ) { continue; }
			const uint64_t ui64Lo = pPatch.Key();
			if ( _ui64Key < ui64Lo || _ui64Key - ui64Lo >= pPatch.vPatched.size() ) { continue; }
			_ui8Original = pPatch.vOriginal[size_t( _ui64Key - ui64Lo )];
			return true;
		}
		return false;
	}

	/**
	 * Counts the changes to a target.
	 *
	 * \param _ui8Target The CDisasmSource::MX_PATCH_TARGETS value.
	 * \return Returns the number of changes.
	 **/
	size_t CDisasmPatches::Count( uint8_t _ui8Target ) const {
		size_t sCount = 0;
		for ( const auto & pPatch : m_vPatches ) {
			if ( pPatch.ui8Target == _ui8Target ) { ++sCount; }
		}
		return sCount;
	}

	/**
	 * Writes the changes to the file as an IPS patch.
	 *
	 * \param _pvFile The file as patched (for the byte before a change at the offset that reads as "EOF"), or nullptr.
	 * \param _vIps Receives the patch.
	 * \return Returns false if a change lies past the 16 MiB an IPS patch can reach.
	 **/
	bool CDisasmPatches::ToIps( const std::vector<uint8_t> * _pvFile, std::vector<uint8_t> &_vIps ) const {
		_vIps.clear();
		try {
			_vIps.push_back( uint8_t( 'P' ) );
			_vIps.push_back( uint8_t( 'A' ) );
			_vIps.push_back( uint8_t( 'T' ) );
			_vIps.push_back( uint8_t( 'C' ) );
			_vIps.push_back( uint8_t( 'H' ) );
			auto fRecord = [&]( uint64_t _ui64Offset, const uint8_t * _pui8Bytes, size_t _sSize ) {
				_vIps.push_back( uint8_t( _ui64Offset >> 16 ) );
				_vIps.push_back( uint8_t( _ui64Offset >> 8 ) );
				_vIps.push_back( uint8_t( _ui64Offset ) );
				_vIps.push_back( uint8_t( _sSize >> 8 ) );
				_vIps.push_back( uint8_t( _sSize ) );
				_vIps.insert( _vIps.end(), _pui8Bytes, _pui8Bytes + _sSize );
			};
			for ( const auto & pPatch : m_vPatches ) {
				if ( pPatch.ui8Target != CDisasmSource::MX_PT_FILE ) { continue; }
				const uint64_t ui64End = pPatch.ui64Offset + pPatch.vPatched.size();
				if ( ui64End - 1 > MX_L_IPS_MAX_OFFSET ) {
					_vIps.clear();
					return false;
				}
				size_t sDone = 0;
				while ( sDone < pPatch.vPatched.size() ) {
					uint64_t ui64Off = pPatch.ui64Offset + sDone;
					size_t sCount = std::min<size_t>( pPatch.vPatched.size() - sDone, 0xFFFF );
					if ( ui64Off == MX_L_IPS_EOF ) {
						if ( sDone == 0 ) {
							if ( !_pvFile || ui64Off - 1 >= _pvFile->size() ) {
								_vIps.clear();
								return false;
							}
							std::vector<uint8_t> vWithBefore;
							vWithBefore.push_back( (*_pvFile)[size_t( ui64Off - 1 )] );
							sCount = std::min<size_t>( pPatch.vPatched.size(), 0xFFFE );
							vWithBefore.insert( vWithBefore.end(), pPatch.vPatched.begin(), pPatch.vPatched.begin() + sCount );
							fRecord( ui64Off - 1, vWithBefore.data(), vWithBefore.size() );
							sDone += sCount;
							continue;
						}
						--sDone;
						--ui64Off;
						sCount = std::min<size_t>( pPatch.vPatched.size() - sDone, 0xFFFF );
					}
					fRecord( ui64Off, &pPatch.vPatched[sDone], sCount );
					sDone += sCount;
				}
			}
			_vIps.push_back( uint8_t( 'E' ) );
			_vIps.push_back( uint8_t( 'O' ) );
			_vIps.push_back( uint8_t( 'F' ) );
			return true;
		}
		catch ( ... ) {
			_vIps.clear();
			return false;
		}
	}

	/**
	 * Reads an IPS patch.
	 *
	 * \param _vIps The patch.
	 * \param _vRecords Receives the records (RLE records are expanded).
	 * \return Returns true if the patch is valid.
	 **/
	bool CDisasmPatches::FromIps( const std::vector<uint8_t> &_vIps, std::vector<MX_RECORD> &_vRecords ) {
		_vRecords.clear();
		try {
			if ( _vIps.size() < 8 || _vIps[0] != 'P' || _vIps[1] != 'A' || _vIps[2] != 'T' || _vIps[3] != 'C' || _vIps[4] != 'H' ) { return false; }
			size_t sPos = 5;
			while ( true ) {
				if ( sPos + 3 > _vIps.size() ) { return false; }
				if ( _vIps[sPos] == 'E' && _vIps[sPos+1] == 'O' && _vIps[sPos+2] == 'F' ) { return true; }
				if ( sPos + 5 > _vIps.size() ) { return false; }
				MX_RECORD rRec;
				rRec.ui64Offset = (uint64_t( _vIps[sPos] ) << 16) | (uint64_t( _vIps[sPos+1] ) << 8) | _vIps[sPos+2];
				const size_t sSize = (size_t( _vIps[sPos+3] ) << 8) | _vIps[sPos+4];
				sPos += 5;
				if ( sSize == 0 ) {
					if ( sPos + 3 > _vIps.size() ) { return false; }
					const size_t sRun = (size_t( _vIps[sPos] ) << 8) | _vIps[sPos+1];
					rRec.vBytes.assign( sRun, _vIps[sPos+2] );
					sPos += 3;
				}
				else {
					if ( sPos + sSize > _vIps.size() ) { return false; }
					rRec.vBytes.assign( _vIps.begin() + sPos, _vIps.begin() + sPos + sSize );
					sPos += sSize;
				}
				if ( !rRec.vBytes.empty() ) {
					if ( _vRecords.size() >= MX_L_MAX_PATCHES ) { return false; }
					_vRecords.push_back( std::move( rRec ) );
				}
			}
		}
		catch ( ... ) {
			_vRecords.clear();
			return false;
		}
	}

	/**
	 * Writes changes as an x64dbg .1337 patch.
	 *
	 * \param _swsModule The module name for the first line.
	 * \param _vRvas The RVA of the first byte of each change in Patches() (UINT64_MAX to leave a change out).
	 * \param _b64 True to write 16-digit RVAs.
	 * \param _swsText Receives the patch.
	 * \return Returns the number of bytes written.
	 **/
	size_t CDisasmPatches::To1337( const CSecureWString &_swsModule, const std::vector<uint64_t> &_vRvas, bool _b64, CSecureWString &_swsText ) const {
		_swsText.clear();
		size_t sBytes = 0;
		try {
			_swsText.push_back( L'>' );
			_swsText += _swsModule;
			for ( size_t I = 0; I < m_vPatches.size() && I < _vRvas.size(); ++I ) {
				if ( _vRvas[I] == UINT64_MAX ) { continue; }
				const MX_PATCH & pPatch = m_vPatches[I];
				for ( size_t J = 0; J < pPatch.vPatched.size(); ++J ) {
					if ( pPatch.vPatched[J] == pPatch.vOriginal[J] ) { continue; }
					_swsText.push_back( L'\r' );
					_swsText.push_back( L'\n' );
					AppendHexDigits( _swsText, _vRvas[I] + J, _b64 ? 16 : 8 );
					_swsText.push_back( L':' );
					AppendHexDigits( _swsText, pPatch.vOriginal[J], 2 );
					_swsText.push_back( L'-' );
					_swsText.push_back( L'>' );
					AppendHexDigits( _swsText, pPatch.vPatched[J], 2 );
					++sBytes;
				}
			}
		}
		catch ( ... ) {
			_swsText.clear();
			return 0;
		}
		return sBytes;
	}

	/**
	 * Reads an x64dbg .1337 patch.
	 *
	 * \param _swsText The patch.
	 * \param _swsModule Receives the module name (the first > line).
	 * \param _vRecords Receives the changes, one byte each, merged into runs where they follow each other.
	 * \return Returns true if at least one change was read and every line was understood.
	 **/
	bool CDisasmPatches::From1337( const CSecureWString &_swsText, CSecureWString &_swsModule, std::vector<MX_RECORD> &_vRecords ) {
		_swsModule.clear();
		_vRecords.clear();
		try {
			size_t sPos = 0;
			while ( sPos < _swsText.size() ) {
				size_t sEnd = sPos;
				while ( sEnd < _swsText.size() && _swsText[sEnd] != L'\n' && _swsText[sEnd] != L'\r' ) { ++sEnd; }
				size_t sA = sPos, sB = sEnd;
				while ( sA < sB && (_swsText[sA] == L' ' || _swsText[sA] == L'\t' || _swsText[sA] == 0xFEFF) ) { ++sA; }
				while ( sB > sA && (_swsText[sB-1] == L' ' || _swsText[sB-1] == L'\t') ) { --sB; }
				sPos = sEnd + 1;
				if ( sA == sB ) { continue; }
				if ( _swsText[sA] == L'>' ) {
					if ( _swsModule.empty() ) { _swsModule.assign( _swsText.begin() + sA + 1, _swsText.begin() + sB ); }
					continue;
				}
				uint64_t ui64Rva = 0;
				size_t sI = sA;
				uint32_t ui32Digits = 0;
				while ( sI < sB && HexDigit( _swsText[sI] ) >= 0 ) {
					if ( ++ui32Digits > 16 ) { return false; }
					ui64Rva = (ui64Rva << 4) | uint64_t( HexDigit( _swsText[sI++] ) );
				}
				if ( !ui32Digits || sI + 7 != sB || _swsText[sI] != L':' || _swsText[sI+3] != L'-' || _swsText[sI+4] != L'>' ) { return false; }
				const int32_t i32O1 = HexDigit( _swsText[sI+1] ), i32O2 = HexDigit( _swsText[sI+2] );
				const int32_t i32N1 = HexDigit( _swsText[sI+5] ), i32N2 = HexDigit( _swsText[sI+6] );
				if ( i32O1 < 0 || i32O2 < 0 || i32N1 < 0 || i32N2 < 0 ) { return false; }
				const uint8_t ui8Old = uint8_t( (i32O1 << 4) | i32O2 ), ui8New = uint8_t( (i32N1 << 4) | i32N2 );
				if ( !_vRecords.empty() && _vRecords.back().ui64Offset + _vRecords.back().vBytes.size() == ui64Rva && _vRecords.back().vBytes.size() < 0x10000 ) {
					_vRecords.back().vBytes.push_back( ui8New );
					_vRecords.back().vOld.push_back( ui8Old );
				}
				else {
					if ( _vRecords.size() >= MX_L_MAX_PATCHES ) { return false; }
					MX_RECORD rRec;
					rRec.ui64Offset = ui64Rva;
					rRec.vBytes.push_back( ui8New );
					rRec.vOld.push_back( ui8Old );
					_vRecords.push_back( std::move( rRec ) );
				}
			}
			return !_vRecords.empty();
		}
		catch ( ... ) {
			_vRecords.clear();
			return false;
		}
	}

	/**
	 * Sorts the changes.
	 **/
	void CDisasmPatches::Sort() {
		std::stable_sort( m_vPatches.begin(), m_vPatches.end(), []( const MX_PATCH &_pL, const MX_PATCH &_pR ) {
			if ( _pL.ui8Target != _pR.ui8Target ) { return _pL.ui8Target < _pR.ui8Target; }
			if ( _pL.ui32Region != _pR.ui32Region ) { return _pL.ui32Region < _pR.ui32Region; }
			if ( _pL.ui64SpaceFirst != _pR.ui64SpaceFirst ) { return _pL.ui64SpaceFirst < _pR.ui64SpaceFirst; }
			return _pL.Key() < _pR.Key();
		} );
	}

}	// namespace mx
