#include "MXPeResources.h"

#include "../Strings/MXStringDecoder.h"
#include "../Utilities/MXUtilities.h"
#include "MXPeObject.h"

#include <algorithm>
#include <cstring>

namespace mx {

	namespace {

		/** The most entries the tree may hold. */
		const size_t													g_sMaxEntries = 65536;

		/** The largest payload that is read. */
		const uint32_t													g_ui32MaxPayload = 256 * 1024 * 1024;

		/** The most transactions that are kept. */
		const size_t													g_sMaxUndo = 512;

		/**
		 * Compares two entries by type, name, and language.
		 *
		 * \param _eA The first entry.
		 * \param _eB The second entry.
		 * \return Returns a negative value, 0, or a positive value.
		 **/
		int																CompareEntries( const CPeResources::MX_ENTRY &_eA, const CPeResources::MX_ENTRY &_eB ) {
			int iCmp = CPeResources::MX_ID::Compare( _eA.idType, _eB.idType );
			if ( iCmp ) { return iCmp; }
			iCmp = CPeResources::MX_ID::Compare( _eA.idName, _eB.idName );
			if ( iCmp ) { return iCmp; }
			return int( _eA.ui16Lang ) - int( _eB.ui16Lang );
		}

		/**
		 * Formats a language ID for transaction names.
		 *
		 * \param _ui16Lang The language ID.
		 * \return Returns the text.
		 **/
		std::wstring													LangText( uint16_t _ui16Lang ) {
			return CPeResourceFormats::Dec( _ui16Lang );
		}

	}	// namespace

	// == MX_ID.
	/**
	 * Compares two identifiers in resource-directory order (strings first, case-insensitively; then IDs ascending).
	 *
	 * \param _iA The first identifier.
	 * \param _iB The second identifier.
	 * \return Returns a negative value, 0, or a positive value.
	 **/
	int CPeResources::MX_ID::Compare( const MX_ID &_iA, const MX_ID &_iB ) {
		if ( _iA.bName != _iB.bName ) { return _iA.bName ? -1 : 1; }
		if ( !_iA.bName ) { return int( _iA.ui16Id ) - int( _iB.ui16Id ); }
		const size_t sLen = std::min( _iA.wsName.size(), _iB.wsName.size() );
		for ( size_t I = 0; I < sLen; ++I ) {
			uint16_t ui16A = uint16_t( _iA.wsName[I] ), ui16B = uint16_t( _iB.wsName[I] );
			if ( ui16A >= 'a' && ui16A <= 'z' ) { ui16A = uint16_t( ui16A - 'a' + 'A' ); }
			if ( ui16B >= 'a' && ui16B <= 'z' ) { ui16B = uint16_t( ui16B - 'a' + 'A' ); }
			if ( ui16A != ui16B ) { return int( ui16A ) - int( ui16B ); }
		}
		return _iA.wsName.size() < _iB.wsName.size() ? -1 : (_iA.wsName.size() > _iB.wsName.size() ? 1 : 0);
	}

	/**
	 * Formats the identifier ("#101" or the string).
	 *
	 * \return Returns the text.
	 **/
	std::wstring CPeResources::MX_ID::Text() const {
		if ( bName ) { return wsName; }
		return _DEC_WS_70659EFF__ + CPeResourceFormats::Dec( ui16Id );
	}

	/**
	 * Parses user input: a decimal or 0x-prefixed number (optionally after '#') becomes an ID, anything else a string.
	 *
	 * \param _wsText The text.
	 * \param _iId Receives the identifier.
	 * \return Returns false if the text is empty or the number is out of range.
	 **/
	bool CPeResources::MX_ID::Parse( const std::wstring &_wsText, MX_ID &_iId ) {
		std::wstring wsText = _wsText;
		while ( wsText.size() && (wsText.back() == L' ' || wsText.back() == L'\t') ) { wsText.pop_back(); }
		while ( wsText.size() && (wsText[0] == L' ' || wsText[0] == L'\t') ) { wsText.erase( wsText.begin() ); }
		if ( wsText.empty() ) { return false; }
		std::wstring wsNum = wsText[0] == L'#' ? wsText.substr( 1 ) : wsText;
		bool bHex = wsNum.size() > 2 && wsNum[0] == L'0' && (wsNum[1] == L'x' || wsNum[1] == L'X');
		if ( bHex ) { wsNum = wsNum.substr( 2 ); }
		uint64_t ui64Val = 0;
		bool bNumber = wsNum.size() && wsNum.size() <= 8;
		for ( wchar_t wcChar : wsNum ) {
			uint32_t ui32Digit;
			if ( wcChar >= L'0' && wcChar <= L'9' ) { ui32Digit = uint32_t( wcChar - L'0' ); }
			else if ( bHex && wcChar >= L'a' && wcChar <= L'f' ) { ui32Digit = uint32_t( wcChar - L'a' + 10 ); }
			else if ( bHex && wcChar >= L'A' && wcChar <= L'F' ) { ui32Digit = uint32_t( wcChar - L'A' + 10 ); }
			else {
				bNumber = false;
				break;
			}
			ui64Val = ui64Val * (bHex ? 16 : 10) + ui32Digit;
		}
		_iId = MX_ID();
		if ( bNumber ) {
			if ( ui64Val == 0 || ui64Val > 0xFFFF ) { return false; }
			_iId.ui16Id = uint16_t( ui64Val );
			return true;
		}
		if ( wsText[0] == L'#' ) { wsText.erase( wsText.begin() ); }
		if ( wsText.empty() || wsText.size() > 0x7FFF ) { return false; }
		_iId.bName = true;
		_iId.wsName = wsText;
		return true;
	}

	/**
	 * Gets the payload.
	 *
	 * \return Returns the bytes (an empty vector if there are none).
	 **/
	const std::vector<uint8_t> & CPeResources::MX_ENTRY::Data() const {
		static const std::vector<uint8_t> s_vEmpty;
		return spData ? (*spData) : s_vEmpty;
	}

	// == Functions.
	/**
	 * Reads the resource tree of a PE file and resets the working document.
	 *
	 * \param _poPe The PE file.
	 * \return Returns false if the resource directory exists but could not be read at all.
	 **/
	bool CPeResources::Load( const CPeObject &_poPe ) {
		m_vEntries.clear();
		m_vOriginal.clear();
		m_vUndo.clear();
		m_vIssues.clear();
		m_ui32RootRva = 0;
		m_ui32TimeDateStamp = 0;
		m_ui32DirVersion = 0;
		if ( !_poPe.HasResourceDesc() ) { return true; }
		const uint32_t ui32Root = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress;
		m_ui32RootRva = ui32Root;
		auto fRead = [&]( uint64_t _ui64Rva, void * _pvDst, size_t _sLen ) {
			return _poPe.ReadRelocBytes( _ui64Rva, _pvDst, _sLen ) == _sLen;
		};
		auto fRd32 = []( const uint8_t * _pui8Src ) { return uint32_t( _pui8Src[0] ) | (uint32_t( _pui8Src[1] ) << 8) | (uint32_t( _pui8Src[2] ) << 16) | (uint32_t( _pui8Src[3] ) << 24); };
		auto fRd16 = []( const uint8_t * _pui8Src ) { return uint16_t( _pui8Src[0] | (uint16_t( _pui8Src[1] ) << 8) ); };
		auto fName = [&]( uint32_t _ui32Field, MX_ID &_iId ) {
			_iId = MX_ID();
			if ( !(_ui32Field & 0x80000000) ) {
				if ( _ui32Field > 0xFFFF ) { m_vIssues.push_back( _DEC_WS_DCE56C99_An_entry_ID_is_larger_than_65535__ + CPeResourceFormats::Hex( _ui32Field, 8 ) ); }
				_iId.ui16Id = uint16_t( _ui32Field );
				return true;
			}
			const uint64_t ui64Rva = uint64_t( ui32Root ) + (_ui32Field & 0x7FFFFFFF);
			uint8_t ui8Len[2];
			if ( !fRead( ui64Rva, ui8Len, 2 ) ) {
				m_vIssues.push_back( _DEC_WS_9BA0641D_A_resource_name_cannot_be_read_at_RVA_ + CPeResourceFormats::Hex( ui64Rva, 8 ) );
				return false;
			}
			const uint16_t ui16Len = std::min<uint16_t>( fRd16( ui8Len ), 0x7FFF );
			std::vector<uint8_t> vChars( size_t( ui16Len ) * 2 );
			if ( ui16Len && !fRead( ui64Rva + 2, vChars.data(), vChars.size() ) ) {
				m_vIssues.push_back( _DEC_WS_445FE358_A_resource_name_is_truncated_at_RVA_ + CPeResourceFormats::Hex( ui64Rva, 8 ) );
				return false;
			}
			_iId.bName = true;
			for ( size_t I = 0; I < ui16Len; ++I ) { _iId.wsName.push_back( wchar_t( fRd16( &vChars[I*2] ) ) ); }
			return true;
		};
		struct MX_DIR {
			uint32_t													ui32Offset;
			uint32_t													ui32Level;
			MX_ID														idType;
			MX_ID														idName;
		};
		std::vector<MX_DIR> vStack;
		vStack.push_back( { 0, 0, MX_ID(), MX_ID() } );
		std::vector<uint32_t> vVisited;
		bool bRootRead = false;
		while ( vStack.size() && m_vEntries.size() < g_sMaxEntries ) {
			const MX_DIR dDir = vStack.back();
			vStack.pop_back();
			if ( std::find( vVisited.begin(), vVisited.end(), dDir.ui32Offset ) != vVisited.end() ) {
				m_vIssues.push_back( _DEC_WS_E4497F49_A_resource_directory_is_referenced_more_than_once__offset_ + CPeResourceFormats::Hex( dDir.ui32Offset, 8 ) + _DEC_WS_F9A6477D____it_was_read_once_ );
				continue;
			}
			if ( vVisited.size() > g_sMaxEntries ) { break; }
			vVisited.push_back( dDir.ui32Offset );
			uint8_t ui8Hdr[16];
			const uint64_t ui64DirRva = uint64_t( ui32Root ) + dDir.ui32Offset;
			if ( !fRead( ui64DirRva, ui8Hdr, sizeof( ui8Hdr ) ) ) {
				m_vIssues.push_back( _DEC_WS_36ED3612_A_resource_directory_cannot_be_read_at_RVA_ + CPeResourceFormats::Hex( ui64DirRva, 8 ) );
				continue;
			}
			if ( dDir.ui32Level == 0 ) {
				bRootRead = true;
				m_ui32TimeDateStamp = fRd32( ui8Hdr + 4 );
				m_ui32DirVersion = fRd32( ui8Hdr + 8 );
			}
			const uint32_t ui32Count = uint32_t( fRd16( ui8Hdr + 12 ) ) + fRd16( ui8Hdr + 14 );
			if ( ui32Count > 4096 ) { m_vIssues.push_back( _DEC_WS_DCA63A34_A_resource_directory_declares_ + CPeResourceFormats::Dec( ui32Count ) + _DEC_WS_7B5439C7__entries__only_4096_were_read_ ); }
			std::vector<MX_DIR> vChildren;
			for ( uint32_t I = 0; I < ui32Count && I < 4096 && m_vEntries.size() < g_sMaxEntries; ++I ) {
				uint8_t ui8Ent[8];
				const uint64_t ui64EntRva = ui64DirRva + 16 + uint64_t( I ) * 8;
				if ( !fRead( ui64EntRva, ui8Ent, sizeof( ui8Ent ) ) ) {
					m_vIssues.push_back( _DEC_WS_F8ED7B61_A_resource_directory_entry_cannot_be_read_at_RVA_ + CPeResourceFormats::Hex( ui64EntRva, 8 ) );
					break;
				}
				MX_ID iId;
				if ( !fName( fRd32( ui8Ent ), iId ) ) { continue; }
				const uint32_t ui32Data = fRd32( ui8Ent + 4 );
				const bool bSubdir = (ui32Data & 0x80000000) != 0;
				if ( dDir.ui32Level < 2 ) {
					if ( !bSubdir ) {
						m_vIssues.push_back( _DEC_WS_F328ED01_A_data_entry_appears_at_level_ + CPeResourceFormats::Dec( dDir.ui32Level + 1 ) + _DEC_WS_E1E89EA7___ + iId.Text() + _DEC_WS_F6CC29E6____it_was_skipped_ );
						continue;
					}
					MX_DIR dChild = { ui32Data & 0x7FFFFFFF, dDir.ui32Level + 1, dDir.idType, dDir.idName };
					if ( dDir.ui32Level == 0 ) { dChild.idType = iId; }
					else { dChild.idName = iId; }
					vChildren.push_back( dChild );
					continue;
				}
				if ( bSubdir ) {
					m_vIssues.push_back( _DEC_WS_D01EE780_A_language_entry_points_to_a_directory_instead_of_data__ + dDir.idType.Text() + _DEC_WS_79D3D2D4__ + dDir.idName.Text() + _DEC_WS_F6CC29E6____it_was_skipped_ );
					continue;
				}
				MX_ENTRY eEntry;
				eEntry.idType = dDir.idType;
				eEntry.idName = dDir.idName;
				eEntry.ui16Lang = iId.bName ? 0 : iId.ui16Id;
				if ( iId.bName ) { m_vIssues.push_back( _DEC_WS_ACF09B5B_A_language_entry_has_a_string_name__ + iId.wsName + _DEC_WS_96AAC086____it_was_read_as_language_0_ ); }
				eEntry.bInFile = true;
				eEntry.bEntryOffset = _poPe.RvaToFileOffset( ui64EntRva, eEntry.ui64EntryFileOffset );
				eEntry.ui32DataEntryRva = uint32_t( uint64_t( ui32Root ) + ui32Data );
				uint8_t ui8De[16];
				if ( !fRead( eEntry.ui32DataEntryRva, ui8De, sizeof( ui8De ) ) ) {
					m_vIssues.push_back( _DEC_WS_3FC83365_A_data_entry_cannot_be_read_at_RVA_ + CPeResourceFormats::Hex( eEntry.ui32DataEntryRva, 8 ) );
					continue;
				}
				eEntry.ui32DataRva = fRd32( ui8De );
				eEntry.ui32OriginalSize = fRd32( ui8De + 4 );
				eEntry.ui32CodePage = fRd32( ui8De + 8 );
				eEntry.ui32Reserved = fRd32( ui8De + 12 );
				eEntry.bFileOffset = eEntry.ui32OriginalSize && _poPe.RvaToFileOffset( eEntry.ui32DataRva, eEntry.ui64FileOffset );
				std::shared_ptr<std::vector<uint8_t>> spData = std::make_shared<std::vector<uint8_t>>();
				if ( eEntry.ui32OriginalSize > g_ui32MaxPayload ) {
					eEntry.bReadable = false;
					m_vIssues.push_back( _DEC_WS_E070B69F_A_payload_is_too_large_to_load__ + dDir.idType.Text() + _DEC_WS_79D3D2D4__ + dDir.idName.Text() + _DEC_WS_D94980DB___ );
				}
				else if ( eEntry.ui32OriginalSize ) {
					spData->resize( eEntry.ui32OriginalSize );
					const uint64_t ui64Got = _poPe.ReadRelocBytes( eEntry.ui32DataRva, spData->data(), spData->size() );
					if ( ui64Got != spData->size() ) {
						spData->resize( size_t( ui64Got ) );
						eEntry.bReadable = false;
						m_vIssues.push_back( _DEC_WS_4588A26F_The_payload_of_ + dDir.idType.Text() + _DEC_WS_79D3D2D4__ + dDir.idName.Text() + _DEC_WS_79D3D2D4__ + LangText( eEntry.ui16Lang ) +
							_DEC_WS_B64FD8D0__is_not_fully_stored_in_the_file__ + CPeResourceFormats::Dec( ui64Got ) + _DEC_WS_CA3410D6__of_ + CPeResourceFormats::Dec( eEntry.ui32OriginalSize ) + _DEC_WS_62DDB9E9__bytes__ );
					}
				}
				eEntry.spData = spData;
				m_vEntries.push_back( std::move( eEntry ) );
			}
			for ( size_t I = vChildren.size(); I-- > 0; ) { vStack.push_back( vChildren[I] ); }
		}
		if ( m_vEntries.size() >= g_sMaxEntries ) { m_vIssues.push_back( _DEC_WS_BDFD0412_The_resource_tree_was_cut_off_at_65536_entries_ ); }
		Sort( m_vEntries );
		for ( size_t I = 1; I < m_vEntries.size(); ++I ) {
			if ( CompareEntries( m_vEntries[I-1], m_vEntries[I] ) == 0 ) {
				m_vIssues.push_back( _DEC_WS_ED98B7DC_Duplicate_entry_ + TypeConstantName( m_vEntries[I].idType ) + _DEC_WS_E96CCF45__ + m_vEntries[I].idName.Text() + _DEC_WS_E1E89EA7___ + LangText( m_vEntries[I].ui16Lang ) + _DEC_WS_D94980DB___ );
			}
		}
		for ( auto & aEntry : m_vEntries ) { aEntry.ui64Key = m_ui64NextKey++; }
		m_vOriginal = m_vEntries;
		return bRootRead;
	}

	/**
	 * Finds an entry.
	 *
	 * \param _idType The type.
	 * \param _idName The name.
	 * \param _ui16Lang The language.
	 * \return Returns the index in Entries(), or SIZE_MAX.
	 **/
	size_t CPeResources::Find( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang ) const {
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].ui16Lang == _ui16Lang && m_vEntries[I].idType == _idType && m_vEntries[I].idName == _idName ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds an entry by its key.
	 *
	 * \param _ui64Key The key.
	 * \return Returns the index in Entries(), or SIZE_MAX.
	 **/
	size_t CPeResources::FindKey( uint64_t _ui64Key ) const {
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].ui64Key == _ui64Key ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds the best entry for a type and name (the given language, else the first language).
	 *
	 * \param _idType The type.
	 * \param _idName The name.
	 * \param _ui16Lang The preferred language.
	 * \return Returns the index in Entries(), or SIZE_MAX.
	 **/
	size_t CPeResources::FindAnyLanguage( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang ) const {
		size_t sFirst = SIZE_MAX;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].idType == _idType && m_vEntries[I].idName == _idName ) {
				if ( m_vEntries[I].ui16Lang == _ui16Lang ) { return I; }
				if ( sFirst == SIZE_MAX ) { sFirst = I; }
			}
		}
		return sFirst;
	}

	/**
	 * Finds the icon or cursor groups that refer to an image.
	 *
	 * \param _sEntry The index of an RT_ICON or RT_CURSOR entry.
	 * \return Returns the indices of the groups.
	 **/
	std::vector<size_t> CPeResources::ReferencingGroups( size_t _sEntry ) const {
		std::vector<size_t> vRet;
		if ( _sEntry >= m_vEntries.size() ) { return vRet; }
		const MX_ENTRY & eImage = m_vEntries[_sEntry];
		if ( eImage.idType.bName || eImage.idName.bName ) { return vRet; }
		const bool bCursor = eImage.idType.ui16Id == CPeResourceFormats::MX_RT_CURSOR;
		if ( !bCursor && eImage.idType.ui16Id != CPeResourceFormats::MX_RT_ICON ) { return vRet; }
		const uint16_t ui16Group = bCursor ? CPeResourceFormats::MX_RT_GROUP_CURSOR : CPeResourceFormats::MX_RT_GROUP_ICON;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			if ( m_vEntries[I].idType.bName || m_vEntries[I].idType.ui16Id != ui16Group ) { continue; }
			std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vGroup;
			CPeResourceFormats::ParseGroup( m_vEntries[I].Data(), bCursor, vGroup );
			for ( auto & aEnt : vGroup ) {
				if ( aEnt.ui16Id == eImage.idName.ui16Id ) {
					vRet.push_back( I );
					break;
				}
			}
		}
		return vRet;
	}

	/**
	 * Adds a resource from a file, converting the file to the resource format (ICO and CUR files become a group and its images).
	 *
	 * \param _idType The type.
	 * \param _idName The name.
	 * \param _ui16Lang The language.
	 * \param _vFile The file.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the resource was added (as one transaction).
	 **/
	bool CPeResources::ImportAdd( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang, const std::vector<uint8_t> &_vFile, std::wstring &_wsError ) {
		if ( Find( _idType, _idName, _ui16Lang ) != SIZE_MAX ) {
			_wsError = TypeConstantName( _idType ) + _DEC_WS_E96CCF45__ + _idName.Text() + _DEC_WS_32DFB6D2__already_exists_for_language_ + LangText( _ui16Lang ) + _DEC_WS_D78EAC7B____Use_Replace_to_change_it_;
			return false;
		}
		if ( m_vEntries.size() >= g_sMaxEntries ) {
			_wsError = _DEC_WS_81B6B4FA_The_resource_tree_is_full_;
			return false;
		}
		const std::wstring wsLabel = _DEC_WS_77CD0DD3_Add_ + TypeConstantName( _idType ) + _DEC_WS_E96CCF45__ + _idName.Text() + _DEC_WS_E1E89EA7___ + LangText( _ui16Lang ) + _DEC_WS_90B077E1__;
		const bool bGroupIcon = !_idType.bName && _idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_ICON;
		const bool bGroupCursor = !_idType.bName && _idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_CURSOR;
		if ( bGroupIcon || bGroupCursor ) {
			bool bCursorFile = false;
			std::vector<CPeResourceFormats::MX_ICO_IMAGE> vImages;
			if ( !CPeResourceFormats::ParseIcoFile( _vFile, bCursorFile, vImages ) ) {
				_wsError = bGroupCursor ? _DEC_WS_AC0FB361_The_file_is_not_a_valid_CUR_file_ : _DEC_WS_85FCFC5D_The_file_is_not_a_valid_ICO_file_;
				return false;
			}
			if ( bCursorFile != bGroupCursor ) {
				_wsError = bGroupCursor ? _DEC_WS_892D2C91_The_file_is_an_icon__ICO___not_a_cursor__CUR__ : _DEC_WS_C372E4FA_The_file_is_a_cursor__CUR___not_an_icon__ICO__;
				return false;
			}
			Begin( wsLabel );
			if ( !WriteGroup( _idName, _ui16Lang, bGroupCursor, vImages, std::vector<uint16_t>(), _wsError ) ) {
				Abandon();
				return false;
			}
			return true;
		}
		std::vector<uint8_t> vData;
		if ( !ConvertFile( _idType, _idName, _vFile, vData, _wsError ) ) { return false; }
		Begin( wsLabel );
		MX_ENTRY eEntry;
		eEntry.idType = _idType;
		eEntry.idName = _idName;
		eEntry.ui16Lang = _ui16Lang;
		eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( vData ) );
		Insert( eEntry );
		return true;
	}

	/**
	 * Replaces the payload of an entry from a file, converting the file to the resource format.
	 *
	 * \param _sEntry The index of the entry.
	 * \param _vFile The file.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the entry was replaced (as one transaction).
	 **/
	bool CPeResources::ImportReplace( size_t _sEntry, const std::vector<uint8_t> &_vFile, std::wstring &_wsError ) {
		if ( _sEntry >= m_vEntries.size() ) {
			_wsError = _DEC_WS_4D513BD6_No_resource_is_selected_;
			return false;
		}
		const MX_ENTRY eOld = m_vEntries[_sEntry];
		const std::wstring wsLabel = _DEC_WS_16A08528_Replace_ + TypeConstantName( eOld.idType ) + _DEC_WS_E96CCF45__ + eOld.idName.Text() + _DEC_WS_E1E89EA7___ + LangText( eOld.ui16Lang ) + _DEC_WS_90B077E1__;
		const bool bStdType = !eOld.idType.bName;
		const bool bGroupIcon = bStdType && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_ICON;
		const bool bGroupCursor = bStdType && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_CURSOR;
		if ( bGroupIcon || bGroupCursor ) {
			bool bCursorFile = false;
			std::vector<CPeResourceFormats::MX_ICO_IMAGE> vImages;
			if ( !CPeResourceFormats::ParseIcoFile( _vFile, bCursorFile, vImages ) || bCursorFile != bGroupCursor ) {
				_wsError = bGroupCursor ? _DEC_WS_AC0FB361_The_file_is_not_a_valid_CUR_file_ : _DEC_WS_85FCFC5D_The_file_is_not_a_valid_ICO_file_;
				return false;
			}
			std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vOld;
			CPeResourceFormats::ParseGroup( eOld.Data(), bGroupCursor, vOld );
			const uint16_t ui16Image = bGroupCursor ? CPeResourceFormats::MX_RT_CURSOR : CPeResourceFormats::MX_RT_ICON;
			std::vector<uint16_t> vExclusive;
			for ( auto & aOld : vOld ) {
				const size_t sImage = Find( MX_ID::Number( ui16Image ), MX_ID::Number( aOld.ui16Id ), eOld.ui16Lang );
				if ( sImage == SIZE_MAX ) { continue; }
				const std::vector<size_t> vRefs = ReferencingGroups( sImage );
				if ( vRefs.size() == 1 && vRefs[0] == _sEntry && std::find( vExclusive.begin(), vExclusive.end(), aOld.ui16Id ) == vExclusive.end() ) { vExclusive.push_back( aOld.ui16Id ); }
			}
			Begin( wsLabel );
			if ( !WriteGroup( eOld.idName, eOld.ui16Lang, bGroupCursor, vImages, vExclusive, _wsError ) ) {
				Abandon();
				return false;
			}
			for ( size_t I = vImages.size(); I < vExclusive.size(); ++I ) {
				const size_t sImage = Find( MX_ID::Number( ui16Image ), MX_ID::Number( vExclusive[I] ), eOld.ui16Lang );
				if ( sImage != SIZE_MAX ) { m_vEntries.erase( m_vEntries.begin() + sImage ); }
			}
			return true;
		}
		std::vector<uint8_t> vData;
		if ( !ConvertFile( eOld.idType, eOld.idName, _vFile, vData, _wsError ) ) { return false; }
		Begin( wsLabel );
		auto fSet = [&]( size_t _sIdx, std::vector<uint8_t> &&_vBytes ) {
			MX_ENTRY & eEntry = m_vEntries[_sIdx];
			eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( _vBytes ) );
			if ( eEntry.ui32State == MX_S_ORIGINAL ) { eEntry.ui32State = MX_S_MODIFIED; }
		};
		const bool bIcon = bStdType && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_ICON;
		const bool bCursor = bStdType && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_CURSOR;
		if ( (bIcon || bCursor) && !eOld.idName.bName ) {
			const std::vector<size_t> vGroups = ReferencingGroups( _sEntry );
			CPeResourceFormats::MX_ICO_IMAGE iiImage = CPeResourceFormats::ImageForPayload( vData, bCursor, nullptr );
			const CPeResourceFormats::MX_GROUP_ENTRY geNew = CPeResourceFormats::EntryForImage( iiImage, bCursor, eOld.idName.ui16Id );
			for ( auto aGroup : vGroups ) {
				std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vGroup;
				CPeResourceFormats::ParseGroup( m_vEntries[aGroup].Data(), bCursor, vGroup );
				for ( auto & aEnt : vGroup ) {
					if ( aEnt.ui16Id == eOld.idName.ui16Id ) {
						aEnt = geNew;
						if ( !bCursor && !aEnt.ui8Colors && iiImage.ui8Colors ) { aEnt.ui8Colors = iiImage.ui8Colors; }
					}
				}
				fSet( aGroup, CPeResourceFormats::BuildGroup( vGroup, bCursor ) );
			}
		}
		fSet( _sEntry, std::move( vData ) );
		return true;
	}

	/**
	 * Deletes an entry (a group also loses the images only it refers to).
	 *
	 * \param _sEntry The index of the entry.
	 * \param _wsError Receives the reason if the deletion is blocked.
	 * \return Returns true if the entry was deleted (as one transaction).
	 **/
	bool CPeResources::Delete( size_t _sEntry, std::wstring &_wsError ) {
		if ( _sEntry >= m_vEntries.size() ) {
			_wsError = _DEC_WS_4D513BD6_No_resource_is_selected_;
			return false;
		}
		bool bBlocked = false;
		const std::wstring wsWhy = DeleteConsequences( _sEntry, bBlocked );
		if ( bBlocked ) {
			_wsError = wsWhy;
			return false;
		}
		const MX_ENTRY eOld = m_vEntries[_sEntry];
		Begin( _DEC_WS_5537F226_Delete_ + TypeConstantName( eOld.idType ) + _DEC_WS_E96CCF45__ + eOld.idName.Text() + _DEC_WS_E1E89EA7___ + LangText( eOld.ui16Lang ) + _DEC_WS_90B077E1__ );
		const bool bGroupIcon = !eOld.idType.bName && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_ICON;
		const bool bGroupCursor = !eOld.idType.bName && eOld.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_CURSOR;
		std::vector<uint64_t> vRemove = { eOld.ui64Key };
		if ( bGroupIcon || bGroupCursor ) {
			std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vGroup;
			CPeResourceFormats::ParseGroup( eOld.Data(), bGroupCursor, vGroup );
			const uint16_t ui16Image = bGroupCursor ? CPeResourceFormats::MX_RT_CURSOR : CPeResourceFormats::MX_RT_ICON;
			for ( auto & aEnt : vGroup ) {
				const size_t sImage = Find( MX_ID::Number( ui16Image ), MX_ID::Number( aEnt.ui16Id ), eOld.ui16Lang );
				if ( sImage == SIZE_MAX ) { continue; }
				const std::vector<size_t> vRefs = ReferencingGroups( sImage );
				if ( vRefs.size() == 1 && vRefs[0] == _sEntry ) { vRemove.push_back( m_vEntries[sImage].ui64Key ); }
			}
		}
		for ( auto aKey : vRemove ) {
			const size_t sIdx = FindKey( aKey );
			if ( sIdx != SIZE_MAX ) { m_vEntries.erase( m_vEntries.begin() + sIdx ); }
		}
		return true;
	}

	/**
	 * Describes what deleting an entry would do, or why it is blocked.
	 *
	 * \param _sEntry The index of the entry.
	 * \param _bBlocked Receives true if the deletion would be refused.
	 * \return Returns the description.
	 **/
	std::wstring CPeResources::DeleteConsequences( size_t _sEntry, bool &_bBlocked ) const {
		_bBlocked = false;
		if ( _sEntry >= m_vEntries.size() ) {
			_bBlocked = true;
			return _DEC_WS_4D513BD6_No_resource_is_selected_;
		}
		const MX_ENTRY & eEntry = m_vEntries[_sEntry];
		const std::wstring wsWhat = TypeDisplayName( eEntry.idType ) + _DEC_WS_E96CCF45__ + eEntry.idName.Text();
		const std::vector<size_t> vGroups = ReferencingGroups( _sEntry );
		if ( vGroups.size() ) {
			size_t sVariants = 0;
			for ( auto & aOther : m_vEntries ) {
				if ( aOther.idType == eEntry.idType && aOther.idName == eEntry.idName ) { ++sVariants; }
			}
			std::wstring wsGroups;
			for ( size_t I = 0; I < vGroups.size() && I < 6; ++I ) {
				if ( I ) { wsGroups += _DEC_WS_43865999___; }
				wsGroups += TypeDisplayName( m_vEntries[vGroups[I]].idType ) + _DEC_WS_E96CCF45__ + m_vEntries[vGroups[I]].idName.Text() + _DEC_WS_E1E89EA7___ + LangText( m_vEntries[vGroups[I]].ui16Lang ) + _DEC_WS_90B077E1__;
			}
			if ( sVariants <= 1 ) {
				_bBlocked = true;
				return wsWhat + _DEC_WS_295A1830__is_referenced_by_ + wsGroups + _DEC_WS_EDF2DF4B____Deleting_this_image_would_leave_a_dangling_reference_in_the_group___Remove_the_group__or_replace_it__first_;
			}
			return wsWhat + _DEC_WS_295A1830__is_referenced_by_ + wsGroups + _DEC_WS_47717DE6___but_other_language_variants_of_the_image_remain__so_the_group_still_resolves_;
		}
		const bool bGroupIcon = !eEntry.idType.bName && eEntry.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_ICON;
		const bool bGroupCursor = !eEntry.idType.bName && eEntry.idType.ui16Id == CPeResourceFormats::MX_RT_GROUP_CURSOR;
		if ( bGroupIcon || bGroupCursor ) {
			std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vGroup;
			CPeResourceFormats::ParseGroup( eEntry.Data(), bGroupCursor, vGroup );
			const uint16_t ui16Image = bGroupCursor ? CPeResourceFormats::MX_RT_CURSOR : CPeResourceFormats::MX_RT_ICON;
			std::wstring wsImages;
			size_t sShared = 0;
			for ( auto & aEnt : vGroup ) {
				const size_t sImage = Find( MX_ID::Number( ui16Image ), MX_ID::Number( aEnt.ui16Id ), eEntry.ui16Lang );
				if ( sImage == SIZE_MAX ) { continue; }
				const std::vector<size_t> vRefs = ReferencingGroups( sImage );
				if ( vRefs.size() == 1 && vRefs[0] == _sEntry ) {
					if ( wsImages.size() ) { wsImages += _DEC_WS_43865999___; }
					wsImages += _DEC_WS_70659EFF__ + CPeResourceFormats::Dec( aEnt.ui16Id );
				}
				else { ++sShared; }
			}
			std::wstring wsText = wsWhat + _DEC_WS_624F0FFF__will_be_removed;
			if ( wsImages.size() ) { wsText += _DEC_WS_B0B286FB___together_with_the_images_only_it_uses__ + wsImages + _DEC_WS_90B077E1__; }
			wsText += _DEC_WS_0ED4E242__;
			if ( sShared ) { wsText += _DEC_WS_EF331695___ + CPeResourceFormats::Dec( sShared ) + _DEC_WS_E3523F99__image_s__shared_with_other_groups_are_kept_; }
			return wsText;
		}
		return wsWhat + _DEC_WS_052B3A86___language_ + LangText( eEntry.ui16Lang ) + _DEC_WS_486E1623___will_be_removed_from_the_working_document___No_other_resource_refers_to_it_;
	}

	/**
	 * Replaces the payload of an entry with new bytes.
	 *
	 * \param _sEntry The index of the entry.
	 * \param _vData The new payload.
	 * \param _wsLabel The name of the transaction.
	 * \return Returns true if the entry was changed (as one transaction).
	 **/
	bool CPeResources::SetData( size_t _sEntry, const std::vector<uint8_t> &_vData, const std::wstring &_wsLabel ) {
		if ( _sEntry >= m_vEntries.size() ) { return false; }
		if ( m_vEntries[_sEntry].Data() == _vData ) { return false; }
		Begin( _wsLabel );
		MX_ENTRY & eEntry = m_vEntries[_sEntry];
		eEntry.spData = std::make_shared<const std::vector<uint8_t>>( _vData );
		if ( eEntry.ui32State == MX_S_ORIGINAL ) { eEntry.ui32State = MX_S_MODIFIED; }
		return true;
	}

	/**
	 * Reverts the last transaction.
	 *
	 * \return Returns true if a transaction was reverted.
	 **/
	bool CPeResources::Undo() {
		if ( m_vUndo.empty() ) { return false; }
		m_vEntries = std::move( m_vUndo.back().vEntries );
		m_vUndo.pop_back();
		return true;
	}

	/**
	 * Gets the names of the transactions, oldest first.
	 *
	 * \return Returns the names.
	 **/
	std::vector<std::wstring> CPeResources::TransactionLabels() const {
		std::vector<std::wstring> vRet;
		for ( auto & aUndo : m_vUndo ) { vRet.push_back( aUndo.wsLabel ); }
		return vRet;
	}

	/**
	 * Lists the differences between the original and the working document.
	 *
	 * \return Returns the changes.
	 **/
	std::vector<CPeResources::MX_CHANGE> CPeResources::Changes() const {
		std::vector<MX_CHANGE> vRet;
		size_t I = 0, J = 0;
		auto fChange = [&]( const MX_ENTRY &_eEntry, uint32_t _ui32Kind, uint64_t _ui64Old, uint64_t _ui64New ) {
			MX_CHANGE cChange;
			cChange.idType = _eEntry.idType;
			cChange.idName = _eEntry.idName;
			cChange.ui16Lang = _eEntry.ui16Lang;
			cChange.ui32Kind = _ui32Kind;
			cChange.ui64OldSize = _ui64Old;
			cChange.ui64NewSize = _ui64New;
			vRet.push_back( cChange );
		};
		while ( I < m_vOriginal.size() || J < m_vEntries.size() ) {
			if ( I >= m_vOriginal.size() ) {
				fChange( m_vEntries[J], MX_C_ADDED, 0, m_vEntries[J].Data().size() );
				++J;
				continue;
			}
			if ( J >= m_vEntries.size() ) {
				fChange( m_vOriginal[I], MX_C_DELETED, m_vOriginal[I].Data().size(), 0 );
				++I;
				continue;
			}
			const int iCmp = CompareEntries( m_vOriginal[I], m_vEntries[J] );
			if ( iCmp < 0 ) {
				fChange( m_vOriginal[I], MX_C_DELETED, m_vOriginal[I].Data().size(), 0 );
				++I;
			}
			else if ( iCmp > 0 ) {
				fChange( m_vEntries[J], MX_C_ADDED, 0, m_vEntries[J].Data().size() );
				++J;
			}
			else {
				if ( m_vOriginal[I].spData != m_vEntries[J].spData && m_vOriginal[I].Data() != m_vEntries[J].Data() ) {
					fChange( m_vEntries[J], MX_C_MODIFIED, m_vOriginal[I].Data().size(), m_vEntries[J].Data().size() );
				}
				++I;
				++J;
			}
		}
		return vRet;
	}

	/**
	 * Determines whether the working document differs from the file.
	 *
	 * \return Returns true if there are changes.
	 **/
	bool CPeResources::HasChanges() const {
		if ( m_vOriginal.size() != m_vEntries.size() ) { return true; }
		return Changes().size() != 0;
	}

	/**
	 * Serializes the working document as a resource directory.
	 *
	 * \param _ui32BaseRva The RVA at which the directory will be placed.
	 * \param _vOut Receives the bytes.
	 * \return Returns false if the directory would be too large.
	 **/
	bool CPeResources::Serialize( uint32_t _ui32BaseRva, std::vector<uint8_t> &_vOut ) const {
		_vOut.clear();
		struct MX_NAME_NODE {
			MX_ID														idName;
			std::vector<size_t>											vLangs;
		};
		struct MX_TYPE_NODE {
			MX_ID														idType;
			std::vector<MX_NAME_NODE>									vNames;
		};
		std::vector<MX_TYPE_NODE> vTypes;
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			const MX_ENTRY & eEntry = m_vEntries[I];
			if ( vTypes.empty() || !(vTypes.back().idType == eEntry.idType) ) {
				vTypes.push_back( MX_TYPE_NODE() );
				vTypes.back().idType = eEntry.idType;
			}
			auto & vNames = vTypes.back().vNames;
			if ( vNames.empty() || !(vNames.back().idName == eEntry.idName) ) {
				vNames.push_back( MX_NAME_NODE() );
				vNames.back().idName = eEntry.idName;
			}
			vNames.back().vLangs.push_back( I );
		}
		uint64_t ui64Dirs = 16 + 8 * uint64_t( vTypes.size() );
		for ( auto & aType : vTypes ) {
			ui64Dirs += 16 + 8 * uint64_t( aType.vNames.size() );
			for ( auto & aName : aType.vNames ) { ui64Dirs += 16 + 8 * uint64_t( aName.vLangs.size() ); }
		}
		std::vector<std::wstring> vStrings;
		std::vector<uint64_t> vStringOffsets;
		uint64_t ui64Strings = 0;
		auto fString = [&]( const MX_ID &_iId ) -> uint64_t {
			for ( size_t I = 0; I < vStrings.size(); ++I ) {
				if ( vStrings[I] == _iId.wsName ) { return vStringOffsets[I]; }
			}
			vStrings.push_back( _iId.wsName );
			vStringOffsets.push_back( ui64Dirs + ui64Strings );
			ui64Strings += 2 + 2 * uint64_t( _iId.wsName.size() );
			return vStringOffsets.back();
		};
		for ( auto & aType : vTypes ) {
			if ( aType.idType.bName ) { fString( aType.idType ); }
			for ( auto & aName : aType.vNames ) {
				if ( aName.idName.bName ) { fString( aName.idName ); }
			}
		}
		const uint64_t ui64DataEntries = AlignUp( ui64Dirs + ui64Strings, 4 );
		uint64_t ui64Payload = AlignUp( ui64DataEntries + 16 * uint64_t( m_vEntries.size() ), 8 );
		std::vector<uint64_t> vPayloadOffsets( m_vEntries.size() );
		for ( size_t I = 0; I < m_vEntries.size(); ++I ) {
			vPayloadOffsets[I] = ui64Payload;
			ui64Payload = AlignUp( ui64Payload + m_vEntries[I].Data().size(), 8 );
		}
		if ( ui64Payload > 0x7FFFFFF0ULL || uint64_t( _ui32BaseRva ) + ui64Payload > 0xFFFFFFF0ULL ) { return false; }
		_vOut.assign( size_t( ui64Payload ), 0 );
		auto fPut16 = [&]( uint64_t _ui64Off, uint16_t _ui16Val ) {
			_vOut[size_t( _ui64Off )] = uint8_t( _ui16Val );
			_vOut[size_t( _ui64Off )+1] = uint8_t( _ui16Val >> 8 );
		};
		auto fPut32 = [&]( uint64_t _ui64Off, uint32_t _ui32Val ) {
			for ( size_t I = 0; I < 4; ++I ) { _vOut[size_t( _ui64Off )+I] = uint8_t( _ui32Val >> (I * 8) ); }
		};
		auto fHeader = [&]( uint64_t _ui64Off, const std::vector<MX_ID> &_vIds ) {
			uint16_t ui16Named = 0, ui16Ids = 0;
			for ( auto & aId : _vIds ) {
				if ( aId.bName ) { ++ui16Named; }
				else { ++ui16Ids; }
			}
			fPut32( _ui64Off + 4, m_ui32TimeDateStamp );
			fPut32( _ui64Off + 8, m_ui32DirVersion );
			fPut16( _ui64Off + 12, ui16Named );
			fPut16( _ui64Off + 14, ui16Ids );
		};
		auto fNameField = [&]( const MX_ID &_iId ) -> uint32_t {
			if ( !_iId.bName ) { return _iId.ui16Id; }
			return 0x80000000U | uint32_t( fString( _iId ) );
		};
		for ( size_t I = 0; I < vStrings.size(); ++I ) {
			fPut16( vStringOffsets[I], uint16_t( vStrings[I].size() ) );
			for ( size_t J = 0; J < vStrings[I].size(); ++J ) { fPut16( vStringOffsets[I] + 2 + J * 2, uint16_t( vStrings[I][J] ) ); }
		}
		uint64_t ui64Next = 16 + 8 * uint64_t( vTypes.size() );
		std::vector<uint64_t> vTypeDirs( vTypes.size() );
		for ( size_t I = 0; I < vTypes.size(); ++I ) {
			vTypeDirs[I] = ui64Next;
			ui64Next += 16 + 8 * uint64_t( vTypes[I].vNames.size() );
		}
		{
			std::vector<MX_ID> vIds;
			for ( auto & aType : vTypes ) { vIds.push_back( aType.idType ); }
			fHeader( 0, vIds );
			for ( size_t I = 0; I < vTypes.size(); ++I ) {
				fPut32( 16 + I * 8, fNameField( vTypes[I].idType ) );
				fPut32( 16 + I * 8 + 4, 0x80000000U | uint32_t( vTypeDirs[I] ) );
			}
		}
		size_t sEntry = 0;
		for ( size_t I = 0; I < vTypes.size(); ++I ) {
			std::vector<MX_ID> vIds;
			for ( auto & aName : vTypes[I].vNames ) { vIds.push_back( aName.idName ); }
			fHeader( vTypeDirs[I], vIds );
			for ( size_t J = 0; J < vTypes[I].vNames.size(); ++J ) {
				const MX_NAME_NODE & nnName = vTypes[I].vNames[J];
				const uint64_t ui64NameDir = ui64Next;
				ui64Next += 16 + 8 * uint64_t( nnName.vLangs.size() );
				fPut32( vTypeDirs[I] + 16 + J * 8, fNameField( nnName.idName ) );
				fPut32( vTypeDirs[I] + 16 + J * 8 + 4, 0x80000000U | uint32_t( ui64NameDir ) );
				std::vector<MX_ID> vLangIds;
				for ( auto aLang : nnName.vLangs ) { vLangIds.push_back( MX_ID::Number( m_vEntries[aLang].ui16Lang ) ); }
				fHeader( ui64NameDir, vLangIds );
				for ( size_t K = 0; K < nnName.vLangs.size(); ++K ) {
					const size_t sIdx = nnName.vLangs[K];
					const MX_ENTRY & eEntry = m_vEntries[sIdx];
					const uint64_t ui64De = ui64DataEntries + 16 * uint64_t( sIdx );
					fPut32( ui64NameDir + 16 + K * 8, eEntry.ui16Lang );
					fPut32( ui64NameDir + 16 + K * 8 + 4, uint32_t( ui64De ) );
					fPut32( ui64De, uint32_t( _ui32BaseRva + vPayloadOffsets[sIdx] ) );
					fPut32( ui64De + 4, uint32_t( eEntry.Data().size() ) );
					fPut32( ui64De + 8, eEntry.ui32CodePage );
					fPut32( ui64De + 12, eEntry.ui32Reserved );
					if ( eEntry.Data().size() ) { std::memcpy( &_vOut[size_t( vPayloadOffsets[sIdx] )], eEntry.Data().data(), eEntry.Data().size() ); }
					++sEntry;
				}
			}
		}
		return sEntry == m_vEntries.size();
	}

	/**
	 * Determines how the working document would be written into a file.
	 *
	 * \param _vFile The file, as it is on disk.
	 * \param _pPlan Receives the plan.
	 * \return Returns false if the file is not a PE file this code can change.
	 **/
	bool CPeResources::PlanRebuild( const std::vector<uint8_t> &_vFile, MX_PLAN &_pPlan ) const {
		_pPlan = MX_PLAN();
		_pPlan.ui64OldFileSize = _pPlan.ui64NewFileSize = _vFile.size();
		MX_HEADERS hHdr;
		std::vector<MX_SECTION> vSections;
		if ( !ReadHeaders( _vFile, hHdr, vSections ) ) {
			_pPlan.ui32Method = MX_RM_IMPOSSIBLE;
			_pPlan.wsReason = _DEC_WS_B269A517_The_file_on_disk_is_not_a_PE_file_that_can_be_changed__its_headers_could_not_be_read__;
			return false;
		}
		if ( !HasChanges() ) {
			_pPlan.wsReason = _DEC_WS_CB9B06F0_There_are_no_pending_changes_;
			return true;
		}
		if ( hHdr.ui32DataDirs <= MX_IMAGE_DIRECTORY_ENTRY_RESOURCE ) {
			_pPlan.ui32Method = MX_RM_IMPOSSIBLE;
			_pPlan.wsReason = _DEC_WS_2B30C834_The_optional_header_has_no_resource_data_directory_entry__NumberOfRvaAndSizes_is_less_than_3__;
			return false;
		}
		_pPlan.bChecksumUpdated = Rd32( _vFile, hHdr.sOpt + 64 ) != 0;
		uint32_t ui32CertOff = 0, ui32CertSize = 0;
		if ( hHdr.ui32DataDirs > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			ui32CertOff = Rd32( _vFile, hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_SECURITY * 8 );
			ui32CertSize = Rd32( _vFile, hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_SECURITY * 8 + 4 );
			if ( !ui32CertOff || !ui32CertSize ) { ui32CertOff = ui32CertSize = 0; }
		}
		if ( m_vEntries.empty() ) {
			_pPlan.ui32Method = MX_RM_REMOVE;
			_pPlan.bSignatureInvalidated = ui32CertSize != 0;
			_pPlan.wsReason = _DEC_WS_BE502BB5_Every_resource_was_deleted__so_the_resource_data_directory_entry_will_be_cleared___The_old_resource_bytes_stay_in_the_file__unused_;
			return true;
		}
		std::vector<uint8_t> vBlob;
		if ( !Serialize( 0, vBlob ) ) {
			_pPlan.ui32Method = MX_RM_IMPOSSIBLE;
			_pPlan.wsReason = _DEC_WS_6E0C2BE6_The_resources_are_too_large_to_serialize_;
			return false;
		}
		_pPlan.ui32DirectorySize = uint32_t( vBlob.size() );
		const uint32_t ui32ResRva = Rd32( _vFile, hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_RESOURCE * 8 );
		uint64_t ui64RawEnd = hHdr.ui32SizeOfHeaders;
		uint32_t ui32MaxVa = 0;
		size_t sLastVa = SIZE_MAX, sLastRaw = SIZE_MAX;
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			if ( vSections[I].ui32RawSize && uint64_t( vSections[I].ui32RawPtr ) + vSections[I].ui32RawSize >= ui64RawEnd ) {
				ui64RawEnd = uint64_t( vSections[I].ui32RawPtr ) + vSections[I].ui32RawSize;
				sLastRaw = I;
			}
			if ( sLastVa == SIZE_MAX || vSections[I].ui32Va >= ui32MaxVa ) {
				ui32MaxVa = vSections[I].ui32Va;
				sLastVa = I;
			}
		}
		ui64RawEnd = std::min<uint64_t>( ui64RawEnd, _vFile.size() );
		uint64_t ui64Overlay = _vFile.size() - ui64RawEnd;
		const bool bCertInOverlay = ui32CertSize && ui32CertOff >= ui64RawEnd && uint64_t( ui32CertOff ) + ui32CertSize <= _vFile.size();
		if ( bCertInOverlay ) { ui64Overlay -= ui32CertSize; }
		size_t sRes = SIZE_MAX;
		if ( ui32ResRva ) {
			for ( size_t I = 0; I < vSections.size(); ++I ) {
				const uint64_t ui64Span = std::max( vSections[I].ui32VirtualSize, vSections[I].ui32RawSize );
				if ( ui32ResRva >= vSections[I].ui32Va && ui32ResRva < vSections[I].ui32Va + ui64Span ) {
					sRes = I;
					break;
				}
			}
		}
		bool bExclusive = sRes != SIZE_MAX && vSections[sRes].ui32Va == ui32ResRva && vSections[sRes].ui32RawSize &&
			uint64_t( vSections[sRes].ui32RawPtr ) + vSections[sRes].ui32RawSize <= _vFile.size();
		if ( bExclusive ) {
			const uint64_t ui64Start = vSections[sRes].ui32Va, ui64End = ui64Start + std::max( vSections[sRes].ui32VirtualSize, vSections[sRes].ui32RawSize );
			for ( uint32_t I = 0; I < hHdr.ui32DataDirs && I < 16; ++I ) {
				if ( I == MX_IMAGE_DIRECTORY_ENTRY_RESOURCE || I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) { continue; }
				const uint32_t ui32Va = Rd32( _vFile, hHdr.sDataDirs + I * 8 ), ui32Size = Rd32( _vFile, hHdr.sDataDirs + I * 8 + 4 );
				if ( ui32Va && ui32Size && ui32Va < ui64End && uint64_t( ui32Va ) + ui32Size > ui64Start ) { bExclusive = false; }
			}
		}
		uint64_t ui64NextVa = UINT64_MAX;
		if ( sRes != SIZE_MAX ) {
			for ( auto & aSect : vSections ) {
				if ( aSect.ui32Va > vSections[sRes].ui32Va ) { ui64NextVa = std::min<uint64_t>( ui64NextVa, aSect.ui32Va ); }
			}
		}
		const std::wstring wsSig = _DEC_WS_9AAE21D0___The_Authenticode_signature_will_no_longer_be_valid_;
		if ( bExclusive && vBlob.size() <= vSections[sRes].ui32RawSize && uint64_t( vSections[sRes].ui32Va ) + vBlob.size() <= ui64NextVa ) {
			_pPlan.ui32Method = MX_RM_IN_PLACE;
			_pPlan.ui32Rva = vSections[sRes].ui32Va;
			_pPlan.ui32Section = uint32_t( sRes );
			_pPlan.bSignatureInvalidated = ui32CertSize != 0;
			_pPlan.wsReason = _DEC_WS_F54869D5_The_new_directory__ + CPeResourceFormats::Dec( vBlob.size() ) + _DEC_WS_7EA95C08__bytes__fits_in_the_existing_resource_section__ +
				CPeResourceFormats::Dec( vSections[sRes].ui32RawSize ) + _DEC_WS_3FB2A3E0__bytes___the_file_layout_does_not_change_ + (ui32CertSize ? wsSig : std::wstring());
			return true;
		}
		if ( bExclusive && sRes == sLastVa && sRes == sLastRaw ) {
			const uint64_t ui64NewRaw = AlignUp( vBlob.size(), hHdr.ui32FileAlign );
			_pPlan.ui32Method = MX_RM_GROW_LAST;
			_pPlan.ui32Rva = vSections[sRes].ui32Va;
			_pPlan.ui32Section = uint32_t( sRes );
			_pPlan.ui64NewFileSize = uint64_t( vSections[sRes].ui32RawPtr ) + ui64NewRaw + ui64Overlay;
			_pPlan.bSignatureRemoved = ui32CertSize != 0;
			_pPlan.bOverlayMoved = ui64Overlay != 0;
			_pPlan.wsReason = _DEC_WS_862D39AA_The_resource_section_is_the_last_section__so_it_grows_from_ + CPeResourceFormats::Dec( vSections[sRes].ui32RawSize ) + _DEC_WS_0B85E70E__to_ +
				CPeResourceFormats::Dec( ui64NewRaw ) + _DEC_WS_0D65C301__bytes___No_other_section_moves_;
			if ( ui64Overlay ) { _pPlan.wsReason += _DEC_WS_1803A0A8___Data_after_the_sections__ + CPeResourceFormats::Dec( ui64Overlay ) + _DEC_WS_0E928625__bytes__moves_with_the_end_of_the_file_; }
			if ( ui32CertSize ) { _pPlan.wsReason += _DEC_WS_40FDC659___The_certificate_table__Authenticode_signature__is_removed_; }
			return true;
		}
		const size_t sTableEnd = hHdr.sSections + size_t( hHdr.ui16Sections ) * 40;
		uint64_t ui64FirstRaw = hHdr.ui32SizeOfHeaders;
		for ( auto & aSect : vSections ) {
			if ( aSect.ui32RawSize && aSect.ui32RawPtr ) { ui64FirstRaw = std::min<uint64_t>( ui64FirstRaw, aSect.ui32RawPtr ); }
		}
		bool bRoom = sTableEnd + 40 <= hHdr.ui32SizeOfHeaders && sTableEnd + 40 <= ui64FirstRaw && sTableEnd + 40 <= _vFile.size() && hHdr.ui16Sections < 96;
		for ( size_t I = sTableEnd; I < sTableEnd + 40 && bRoom; ++I ) {
			if ( _vFile[I] ) { bRoom = false; }
		}
		if ( !bRoom ) {
			_pPlan.ui32Method = MX_RM_IMPOSSIBLE;
			_pPlan.wsReason = _DEC_WS_F54869D5_The_new_directory__ + CPeResourceFormats::Dec( vBlob.size() ) + _DEC_WS_F030EE89__bytes__does_not_fit_in_the_resource_section__the_resource_section_is_not_the_last_section__and_the_headers_have_no_room_for_another_section_header___Moving_the_other_sections_is_not_supported_;
			return false;
		}
		uint64_t ui64NewVa = AlignUp( hHdr.ui32SizeOfHeaders, hHdr.ui32SectionAlign );
		for ( auto & aSect : vSections ) {
			ui64NewVa = std::max( ui64NewVa, AlignUp( uint64_t( aSect.ui32Va ) + (aSect.ui32VirtualSize ? aSect.ui32VirtualSize : aSect.ui32RawSize), hHdr.ui32SectionAlign ) );
		}
		const uint64_t ui64RawPtr = AlignUp( ui64RawEnd, hHdr.ui32FileAlign );
		const uint64_t ui64NewRaw = AlignUp( vBlob.size(), hHdr.ui32FileAlign );
		if ( ui64NewVa + vBlob.size() > 0xFFFFFFF0ULL || ui64RawPtr + ui64NewRaw > 0xFFFFFFF0ULL ) {
			_pPlan.ui32Method = MX_RM_IMPOSSIBLE;
			_pPlan.wsReason = _DEC_WS_F6289263_A_new_section_would_exceed_the_4_GB_limit_of_the_image_;
			return false;
		}
		_pPlan.ui32Method = MX_RM_NEW_SECTION;
		_pPlan.ui32Rva = uint32_t( ui64NewVa );
		_pPlan.ui32Section = hHdr.ui16Sections;
		_pPlan.ui64NewFileSize = ui64RawPtr + ui64NewRaw + ui64Overlay;
		_pPlan.bSignatureRemoved = ui32CertSize != 0;
		_pPlan.bOverlayMoved = ui64Overlay != 0;
		_pPlan.wsReason = _DEC_WS_F54869D5_The_new_directory__ + CPeResourceFormats::Dec( vBlob.size() ) + _DEC_WS_1F14FA7B__bytes__is_written_to_a_new_section___rsrc2__at_RVA_ + CPeResourceFormats::Hex( ui64NewVa, 8 ) +
			_DEC_WS_A82B7A7E____The_old_resource_bytes_stay_in_the_file__unused_;
		if ( ui64Overlay ) { _pPlan.wsReason += _DEC_WS_1803A0A8___Data_after_the_sections__ + CPeResourceFormats::Dec( ui64Overlay ) + _DEC_WS_B9378938__bytes__moves_to_the_end_of_the_file_; }
		if ( ui32CertSize ) { _pPlan.wsReason += _DEC_WS_40FDC659___The_certificate_table__Authenticode_signature__is_removed_; }
		return true;
	}

	/**
	 * Writes the working document into a file image.
	 *
	 * \param _vFile The file, as it is on disk; receives the rebuilt file.
	 * \param _pPlan Receives the plan that was carried out.
	 * \return Returns false (leaving _vFile unchanged) if the rebuild is impossible.
	 **/
	bool CPeResources::Rebuild( std::vector<uint8_t> &_vFile, MX_PLAN &_pPlan ) const {
		if ( !PlanRebuild( _vFile, _pPlan ) ) { return false; }
		if ( _pPlan.ui32Method == MX_RM_NONE ) { return true; }
		if ( _pPlan.ui32Method == MX_RM_IMPOSSIBLE ) { return false; }
		MX_HEADERS hHdr;
		std::vector<MX_SECTION> vSections;
		if ( !ReadHeaders( _vFile, hHdr, vSections ) ) { return false; }
		const size_t sResDir = hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_RESOURCE * 8;
		const size_t sCertDir = hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_SECURITY * 8;
		const uint32_t ui32CertOff = hHdr.ui32DataDirs > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ? Rd32( _vFile, sCertDir ) : 0;
		const uint32_t ui32CertSize = hHdr.ui32DataDirs > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ? Rd32( _vFile, sCertDir + 4 ) : 0;
		std::vector<uint8_t> vOut;
		auto fFinish = [&]( std::vector<uint8_t> &_vImage ) {
			if ( _pPlan.bChecksumUpdated ) { Wr32( _vImage, hHdr.sOpt + 64, Checksum( _vImage, hHdr.sOpt + 64 ) ); }
			_vFile.swap( _vImage );
			return true;
		};
		if ( _pPlan.ui32Method == MX_RM_REMOVE ) {
			vOut = _vFile;
			Wr32( vOut, sResDir, 0 );
			Wr32( vOut, sResDir + 4, 0 );
			return fFinish( vOut );
		}
		std::vector<uint8_t> vBlob;
		if ( !Serialize( _pPlan.ui32Rva, vBlob ) || vBlob.size() != _pPlan.ui32DirectorySize ) { return false; }
		if ( _pPlan.ui32Method == MX_RM_IN_PLACE ) {
			const MX_SECTION & sSect = vSections[_pPlan.ui32Section];
			vOut = _vFile;
			std::memset( &vOut[sSect.ui32RawPtr], 0, sSect.ui32RawSize );
			std::memcpy( &vOut[sSect.ui32RawPtr], vBlob.data(), vBlob.size() );
			Wr32( vOut, hHdr.sSections + size_t( _pPlan.ui32Section ) * 40 + 8, uint32_t( vBlob.size() ) );
			Wr32( vOut, sResDir, _pPlan.ui32Rva );
			Wr32( vOut, sResDir + 4, uint32_t( vBlob.size() ) );
			return fFinish( vOut );
		}

		uint64_t ui64RawEnd = hHdr.ui32SizeOfHeaders;
		for ( auto & aSect : vSections ) {
			if ( aSect.ui32RawSize ) { ui64RawEnd = std::max<uint64_t>( ui64RawEnd, uint64_t( aSect.ui32RawPtr ) + aSect.ui32RawSize ); }
		}
		ui64RawEnd = std::min<uint64_t>( ui64RawEnd, _vFile.size() );
		const bool bCertInOverlay = ui32CertSize && ui32CertOff >= ui64RawEnd && uint64_t( ui32CertOff ) + ui32CertSize <= _vFile.size();
		std::vector<uint8_t> vOverlay;
		for ( uint64_t I = ui64RawEnd; I < _vFile.size(); ++I ) {
			if ( bCertInOverlay && I >= ui32CertOff && I < uint64_t( ui32CertOff ) + ui32CertSize ) { continue; }
			vOverlay.push_back( _vFile[size_t( I )] );
		}
		uint64_t ui64NewRawEnd = 0;
		uint64_t ui64NewImageEnd = 0;
		if ( _pPlan.ui32Method == MX_RM_GROW_LAST ) {
			const MX_SECTION & sSect = vSections[_pPlan.ui32Section];
			const uint64_t ui64NewRaw = AlignUp( vBlob.size(), hHdr.ui32FileAlign );
			vOut.assign( _vFile.begin(), _vFile.begin() + sSect.ui32RawPtr );
			vOut.insert( vOut.end(), vBlob.begin(), vBlob.end() );
			vOut.resize( size_t( uint64_t( sSect.ui32RawPtr ) + ui64NewRaw ), 0 );
			const size_t sHdr = hHdr.sSections + size_t( _pPlan.ui32Section ) * 40;
			Wr32( vOut, sHdr + 8, uint32_t( vBlob.size() ) );
			Wr32( vOut, sHdr + 16, uint32_t( ui64NewRaw ) );
			ui64NewRawEnd = vOut.size();
			ui64NewImageEnd = AlignUp( uint64_t( sSect.ui32Va ) + vBlob.size(), hHdr.ui32SectionAlign );
		}
		else {
			const uint64_t ui64RawPtr = AlignUp( ui64RawEnd, hHdr.ui32FileAlign );
			const uint64_t ui64NewRaw = AlignUp( vBlob.size(), hHdr.ui32FileAlign );
			vOut.assign( _vFile.begin(), _vFile.begin() + size_t( ui64RawEnd ) );
			vOut.resize( size_t( ui64RawPtr ), 0 );
			vOut.insert( vOut.end(), vBlob.begin(), vBlob.end() );
			vOut.resize( size_t( ui64RawPtr + ui64NewRaw ), 0 );
			const size_t sHdr = hHdr.sSections + size_t( hHdr.ui16Sections ) * 40;
			const char cName[8] = { '.', 'r', 's', 'r', 'c', '2', 0, 0 };
			std::memcpy( &vOut[sHdr], cName, 8 );
			Wr32( vOut, sHdr + 8, uint32_t( vBlob.size() ) );
			Wr32( vOut, sHdr + 12, _pPlan.ui32Rva );
			Wr32( vOut, sHdr + 16, uint32_t( ui64NewRaw ) );
			Wr32( vOut, sHdr + 20, uint32_t( ui64RawPtr ) );
			Wr32( vOut, sHdr + 36, 0x40000040 );
			const uint16_t ui16Count = uint16_t( hHdr.ui16Sections + 1 );
			vOut[hHdr.sPe+6] = uint8_t( ui16Count );
			vOut[hHdr.sPe+7] = uint8_t( ui16Count >> 8 );
			ui64NewRawEnd = vOut.size();
			ui64NewImageEnd = AlignUp( uint64_t( _pPlan.ui32Rva ) + vBlob.size(), hHdr.ui32SectionAlign );
		}
		vOut.insert( vOut.end(), vOverlay.begin(), vOverlay.end() );
		const uint32_t ui32OldImage = Rd32( vOut, hHdr.sOpt + 56 );
		Wr32( vOut, hHdr.sOpt + 56, uint32_t( std::max<uint64_t>( ui32OldImage, ui64NewImageEnd ) ) );
		Wr32( vOut, sResDir, _pPlan.ui32Rva );
		Wr32( vOut, sResDir + 4, uint32_t( vBlob.size() ) );
		if ( ui32CertSize && hHdr.ui32DataDirs > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			Wr32( vOut, sCertDir, 0 );
			Wr32( vOut, sCertDir + 4, 0 );
		}
		if ( hHdr.ui32DataDirs > MX_IMAGE_DIRECTORY_ENTRY_DEBUG && vOverlay.size() ) {
			const uint32_t ui32DbgRva = Rd32( _vFile, hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_DEBUG * 8 );
			const uint32_t ui32DbgSize = Rd32( _vFile, hHdr.sDataDirs + MX_IMAGE_DIRECTORY_ENTRY_DEBUG * 8 + 4 );
			uint64_t ui64DbgOff = 0;
			bool bFound = false;
			for ( auto & aSect : vSections ) {
				if ( ui32DbgRva >= aSect.ui32Va && ui32DbgRva - aSect.ui32Va < aSect.ui32RawSize ) {
					ui64DbgOff = uint64_t( aSect.ui32RawPtr ) + (ui32DbgRva - aSect.ui32Va);
					bFound = true;
					break;
				}
			}
			if ( bFound && ui32DbgSize && ui64DbgOff + ui32DbgSize <= ui64RawEnd ) {
				for ( uint32_t I = 0; I + 28 <= ui32DbgSize && I < 28 * 256; I += 28 ) {
					const size_t sPtr = size_t( ui64DbgOff + I + 24 );
					const uint32_t ui32Ptr = Rd32( _vFile, sPtr );
					if ( ui32Ptr < ui64RawEnd ) { continue; }
					int64_t i64Shift = int64_t( ui64NewRawEnd ) - int64_t( ui64RawEnd );
					if ( bCertInOverlay && ui32Ptr >= uint64_t( ui32CertOff ) + ui32CertSize ) { i64Shift -= int64_t( ui32CertSize ); }
					if ( sPtr + 4 <= vOut.size() ) { Wr32( vOut, sPtr, uint32_t( int64_t( ui32Ptr ) + i64Shift ) ); }
				}
			}
		}
		return fFinish( vOut );
	}

	/**
	 * Computes the PE checksum of a file.
	 *
	 * \param _vFile The file.
	 * \param _sChecksumOffset The offset of the CheckSum field (treated as 0).
	 * \return Returns the checksum.
	 **/
	uint32_t CPeResources::Checksum( const std::vector<uint8_t> &_vFile, size_t _sChecksumOffset ) {
		uint64_t ui64Sum = 0;
		const size_t sLen = _vFile.size();
		for ( size_t I = 0; I < sLen; I += 2 ) {
			uint32_t ui32Word = _vFile[I];
			if ( I + 1 < sLen ) { ui32Word |= uint32_t( _vFile[I+1] ) << 8; }
			if ( I >= _sChecksumOffset && I < _sChecksumOffset + 4 ) { ui32Word = 0; }
			ui64Sum += ui32Word;
			ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
		}
		ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
		ui64Sum &= 0xFFFF;
		return uint32_t( ui64Sum + sLen );
	}

	/**
	 * Sorts entries in resource-directory order.
	 *
	 * \param _vEntries The entries.
	 **/
	void CPeResources::Sort( std::vector<MX_ENTRY> &_vEntries ) {
		std::stable_sort( _vEntries.begin(), _vEntries.end(), []( const MX_ENTRY &_eA, const MX_ENTRY &_eB ) { return CompareEntries( _eA, _eB ) < 0; } );
	}

	/**
	 * Gets the display name of a type ("Icon Group" for standard types, otherwise the identifier).
	 *
	 * \param _idType The type.
	 * \return Returns the name.
	 **/
	std::wstring CPeResources::TypeDisplayName( const MX_ID &_idType ) {
		if ( _idType.bName ) { return _idType.wsName; }
		const std::wstring wsName = CPeResourceFormats::TypeName( _idType.ui16Id );
		return wsName.size() ? wsName : _idType.Text();
	}

	/**
	 * Gets the constant or identifier of a type ("RT_GROUP_ICON" for standard types, otherwise the identifier).
	 *
	 * \param _idType The type.
	 * \return Returns the text.
	 **/
	std::wstring CPeResources::TypeConstantName( const MX_ID &_idType ) {
		if ( _idType.bName ) { return _idType.wsName; }
		const std::wstring wsName = CPeResourceFormats::TypeConstant( _idType.ui16Id );
		return wsName.size() ? wsName : _idType.Text();
	}

	/**
	 * Starts a transaction.
	 *
	 * \param _wsLabel The name of the transaction.
	 **/
	void CPeResources::Begin( const std::wstring &_wsLabel ) {
		if ( m_vUndo.size() >= g_sMaxUndo ) { m_vUndo.erase( m_vUndo.begin() ); }
		MX_UNDO uUndo;
		uUndo.wsLabel = _wsLabel;
		uUndo.vEntries = m_vEntries;
		m_vUndo.push_back( std::move( uUndo ) );
	}

	/**
	 * Abandons the transaction just started, restoring the entries.
	 **/
	void CPeResources::Abandon() {
		Undo();
	}

	/**
	 * Adds an entry to the working document (inside a transaction).
	 *
	 * \param _eEntry The entry.
	 * \return Returns the index of the new entry.
	 **/
	size_t CPeResources::Insert( MX_ENTRY _eEntry ) {
		_eEntry.ui64Key = m_ui64NextKey++;
		_eEntry.ui32State = MX_S_ADDED;
		_eEntry.bInFile = false;
		_eEntry.bFileOffset = false;
		_eEntry.bEntryOffset = false;
		_eEntry.ui32DataEntryRva = _eEntry.ui32DataRva = _eEntry.ui32OriginalSize = 0;
		const uint64_t ui64Key = _eEntry.ui64Key;
		m_vEntries.push_back( std::move( _eEntry ) );
		Sort( m_vEntries );
		return FindKey( ui64Key );
	}

	/**
	 * Gets an ID that no entry of a type uses in any language.
	 *
	 * \param _ui16Type The type.
	 * \param _vReserved IDs to avoid as well.
	 * \return Returns the ID, or 0 if every ID is used.
	 **/
	uint16_t CPeResources::UnusedId( uint16_t _ui16Type, const std::vector<uint16_t> &_vReserved ) const {
		std::vector<uint8_t> vUsed( 0x10000, 0 );
		for ( auto & aEntry : m_vEntries ) {
			if ( !aEntry.idType.bName && aEntry.idType.ui16Id == _ui16Type && !aEntry.idName.bName ) { vUsed[aEntry.idName.ui16Id] = 1; }
		}
		for ( auto aId : _vReserved ) { vUsed[aId] = 1; }
		for ( uint32_t I = 1; I < 0x10000; ++I ) {
			if ( !vUsed[I] ) { return uint16_t( I ); }
		}
		return 0;
	}

	/**
	 * Converts a file to the payload of a non-group resource type.
	 *
	 * \param _idType The type.
	 * \param _idName The name (used for string-table blocks).
	 * \param _vFile The file.
	 * \param _vOut Receives the payload.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the file was converted.
	 **/
	bool CPeResources::ConvertFile( const MX_ID &_idType, const MX_ID &_idName, const std::vector<uint8_t> &_vFile, std::vector<uint8_t> &_vOut, std::wstring &_wsError ) const {
		_vOut.clear();
		if ( _vFile.size() > g_ui32MaxPayload ) {
			_wsError = _DEC_WS_DD10EF5E_The_file_is_too_large_for_a_resource_;
			return false;
		}
		if ( _idType.bName ) {
			_vOut = _vFile;
			return true;
		}
		switch ( _idType.ui16Id ) {
			case CPeResourceFormats::MX_RT_BITMAP : {
				if ( _vFile.size() >= 2 && _vFile[0] == 'B' && _vFile[1] == 'M' ) {
					if ( !CPeResourceFormats::DibFromBmpFile( _vFile, _vOut ) ) {
						_wsError = _DEC_WS_091FF44D_The_BMP_file_is_not_valid_;
						return false;
					}
					return true;
				}
				if ( !CPeResourceFormats::ParseDib( _vFile ).bValid ) {
					_wsError = _DEC_WS_69BF2B7C_The_file_is_neither_a_BMP_file_nor_a_DIB_;
					return false;
				}
				_vOut = _vFile;
				return true;
			}
			case CPeResourceFormats::MX_RT_MANIFEST : {
				CPeResourceFormats::MX_TEXT_ENCODING teEnc;
				const std::wstring wsText = CPeResourceFormats::DecodeText( _vFile, teEnc );
				if ( teEnc == CPeResourceFormats::MX_TE_UTF16LE || teEnc == CPeResourceFormats::MX_TE_UTF16LE_NOBOM || teEnc == CPeResourceFormats::MX_TE_UTF16BE ) {
					_vOut = CPeResourceFormats::EncodeText( wsText, CPeResourceFormats::MX_TE_UTF8 );
				}
				else { _vOut = _vFile; }
				return true;
			}
			case CPeResourceFormats::MX_RT_STRING : {
				if ( _idName.bName ) {
					_wsError = _DEC_WS_747738BC_String_table_blocks_must_have_a_numeric_ID_;
					return false;
				}
				if ( CPeResourceFormats::IsTextFormat( CPeResourceFormats::DetectFormat( _vFile ) ) ) {
					std::vector<std::wstring> vStrings;
					if ( !CPeResourceFormats::StringBlockFromCsv( _vFile, _idName.ui16Id, vStrings, _wsError ) ) { return false; }
					_vOut = CPeResourceFormats::BuildStringBlock( vStrings );
					return true;
				}
				std::vector<std::wstring> vStrings;
				if ( !CPeResourceFormats::ParseStringBlock( _vFile, vStrings ) ) {
					_wsError = _DEC_WS_1847CFA6_The_file_is_neither_a_CSV_file_nor_a_binary_string_table_block_;
					return false;
				}
				_vOut = _vFile;
				return true;
			}
			case CPeResourceFormats::MX_RT_ICON : {}		MX_FALLTHROUGH
			case CPeResourceFormats::MX_RT_CURSOR : {
				const bool bCursor = _idType.ui16Id == CPeResourceFormats::MX_RT_CURSOR;
				bool bCursorFile = false;
				std::vector<CPeResourceFormats::MX_ICO_IMAGE> vImages;
				if ( CPeResourceFormats::ParseIcoFile( _vFile, bCursorFile, vImages ) ) {
					if ( bCursorFile != bCursor ) {
						_wsError = bCursor ? _DEC_WS_892D2C91_The_file_is_an_icon__ICO___not_a_cursor__CUR__ : _DEC_WS_C372E4FA_The_file_is_a_cursor__CUR___not_an_icon__ICO__;
						return false;
					}
					_vOut = CPeResourceFormats::PayloadForImage( vImages[0], bCursor );
					return true;
				}
				if ( !CPeResourceFormats::ParseImage( _vFile, bCursor ).bValid ) {
					_wsError = bCursor ? _DEC_WS_78F65351_The_file_is_neither_a_CUR_file_nor_a_cursor_image_ : _DEC_WS_8F68323D_The_file_is_neither_an_ICO_file_nor_an_icon_image_;
					return false;
				}
				_vOut = _vFile;
				return true;
			}
			default : {
				_vOut = _vFile;
				return true;
			}
		}
	}

	/**
	 * Writes the images of an ICO or CUR file as a group, reusing the given image IDs first (inside a transaction).
	 *
	 * \param _idName The name of the group.
	 * \param _ui16Lang The language.
	 * \param _bCursor True for cursors.
	 * \param _vImages The images.
	 * \param _vReuse IDs to overwrite first.
	 * \param _wsError Receives the reason on failure.
	 * \return Returns true if the group and its images were written.
	 **/
	bool CPeResources::WriteGroup( const MX_ID &_idName, uint16_t _ui16Lang, bool _bCursor, const std::vector<CPeResourceFormats::MX_ICO_IMAGE> &_vImages,
		const std::vector<uint16_t> &_vReuse, std::wstring &_wsError ) {
		const uint16_t ui16Image = _bCursor ? CPeResourceFormats::MX_RT_CURSOR : CPeResourceFormats::MX_RT_ICON;
		const uint16_t ui16Group = _bCursor ? CPeResourceFormats::MX_RT_GROUP_CURSOR : CPeResourceFormats::MX_RT_GROUP_ICON;
		std::vector<uint16_t> vIds;
		std::vector<uint16_t> vReserved = _vReuse;
		for ( size_t I = 0; I < _vImages.size(); ++I ) {
			uint16_t ui16Id = I < _vReuse.size() ? _vReuse[I] : UnusedId( ui16Image, vReserved );
			if ( !ui16Id ) {
				_wsError = _DEC_WS_F07AE70F_There_are_no_free_image_IDs_;
				return false;
			}
			vReserved.push_back( ui16Id );
			vIds.push_back( ui16Id );
		}
		std::vector<CPeResourceFormats::MX_GROUP_ENTRY> vGroup;
		for ( size_t I = 0; I < _vImages.size(); ++I ) {
			std::vector<uint8_t> vPayload = CPeResourceFormats::PayloadForImage( _vImages[I], _bCursor );
			vGroup.push_back( CPeResourceFormats::EntryForImage( _vImages[I], _bCursor, vIds[I] ) );
			const size_t sExisting = Find( MX_ID::Number( ui16Image ), MX_ID::Number( vIds[I] ), _ui16Lang );
			if ( sExisting != SIZE_MAX ) {
				MX_ENTRY & eEntry = m_vEntries[sExisting];
				eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( vPayload ) );
				if ( eEntry.ui32State == MX_S_ORIGINAL ) { eEntry.ui32State = MX_S_MODIFIED; }
			}
			else {
				MX_ENTRY eEntry;
				eEntry.idType = MX_ID::Number( ui16Image );
				eEntry.idName = MX_ID::Number( vIds[I] );
				eEntry.ui16Lang = _ui16Lang;
				eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( vPayload ) );
				Insert( eEntry );
			}
		}
		std::vector<uint8_t> vGroupData = CPeResourceFormats::BuildGroup( vGroup, _bCursor );
		const size_t sGroup = Find( MX_ID::Number( ui16Group ), _idName, _ui16Lang );
		if ( sGroup != SIZE_MAX ) {
			MX_ENTRY & eEntry = m_vEntries[sGroup];
			eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( vGroupData ) );
			if ( eEntry.ui32State == MX_S_ORIGINAL ) { eEntry.ui32State = MX_S_MODIFIED; }
		}
		else {
			MX_ENTRY eEntry;
			eEntry.idType = MX_ID::Number( ui16Group );
			eEntry.idName = _idName;
			eEntry.ui16Lang = _ui16Lang;
			eEntry.spData = std::make_shared<const std::vector<uint8_t>>( std::move( vGroupData ) );
			Insert( eEntry );
		}
		return true;
	}

	/**
	 * Reads the headers of a file image.
	 *
	 * \param _vFile The file.
	 * \param _hHeaders Receives the headers.
	 * \param _vSections Receives the sections.
	 * \return Returns false if the file is not a PE file.
	 **/
	bool CPeResources::ReadHeaders( const std::vector<uint8_t> &_vFile, MX_HEADERS &_hHeaders, std::vector<MX_SECTION> &_vSections ) {
		_vSections.clear();
		if ( _vFile.size() < 0x40 || _vFile[0] != 'M' || _vFile[1] != 'Z' ) { return false; }
		_hHeaders.sPe = Rd32( _vFile, 0x3C );
		if ( _hHeaders.sPe > _vFile.size() || _vFile.size() - _hHeaders.sPe < 24 ) { return false; }
		if ( Rd32( _vFile, _hHeaders.sPe ) != 0x00004550 ) { return false; }
		_hHeaders.ui16Sections = uint16_t( _vFile[_hHeaders.sPe+6] | (uint16_t( _vFile[_hHeaders.sPe+7] ) << 8) );
		const uint16_t ui16OptSize = uint16_t( _vFile[_hHeaders.sPe+20] | (uint16_t( _vFile[_hHeaders.sPe+21] ) << 8) );
		_hHeaders.sOpt = _hHeaders.sPe + 24;
		if ( _hHeaders.sOpt + 2 > _vFile.size() ) { return false; }
		const uint16_t ui16Magic = uint16_t( _vFile[_hHeaders.sOpt] | (uint16_t( _vFile[_hHeaders.sOpt+1] ) << 8) );
		if ( ui16Magic != 0x10B && ui16Magic != 0x20B ) { return false; }
		_hHeaders.b64 = ui16Magic == 0x20B;
		const size_t sDirCount = _hHeaders.sOpt + (_hHeaders.b64 ? 108 : 92);
		_hHeaders.sDataDirs = sDirCount + 4;
		if ( _hHeaders.sDataDirs > _vFile.size() ) { return false; }
		_hHeaders.ui32SectionAlign = Rd32( _vFile, _hHeaders.sOpt + 32 );
		_hHeaders.ui32FileAlign = Rd32( _vFile, _hHeaders.sOpt + 36 );
		_hHeaders.ui32SizeOfHeaders = Rd32( _vFile, _hHeaders.sOpt + 60 );
		_hHeaders.ui32DataDirs = std::min<uint32_t>( Rd32( _vFile, sDirCount ), 16 );
		if ( _hHeaders.sDataDirs + size_t( _hHeaders.ui32DataDirs ) * 8 > _hHeaders.sOpt + ui16OptSize ) { return false; }
		if ( !_hHeaders.ui32SectionAlign || !_hHeaders.ui32FileAlign || (_hHeaders.ui32FileAlign & (_hHeaders.ui32FileAlign - 1)) || (_hHeaders.ui32SectionAlign & (_hHeaders.ui32SectionAlign - 1)) ) { return false; }
		_hHeaders.sSections = _hHeaders.sOpt + ui16OptSize;
		if ( _hHeaders.sSections + size_t( _hHeaders.ui16Sections ) * 40 > _vFile.size() ) { return false; }
		for ( uint32_t I = 0; I < _hHeaders.ui16Sections; ++I ) {
			const size_t sHdr = _hHeaders.sSections + size_t( I ) * 40;
			MX_SECTION sSect;
			sSect.ui32VirtualSize = Rd32( _vFile, sHdr + 8 );
			sSect.ui32Va = Rd32( _vFile, sHdr + 12 );
			sSect.ui32RawSize = Rd32( _vFile, sHdr + 16 );
			sSect.ui32RawPtr = Rd32( _vFile, sHdr + 20 );
			_vSections.push_back( sSect );
		}
		return true;
	}

	/**
	 * Reads a DWORD from a file image.
	 *
	 * \param _vFile The file.
	 * \param _sOff The offset.
	 * \return Returns the value, or 0 if it is out of range.
	 **/
	uint32_t CPeResources::Rd32( const std::vector<uint8_t> &_vFile, size_t _sOff ) {
		if ( _sOff > _vFile.size() || _vFile.size() - _sOff < 4 ) { return 0; }
		return uint32_t( _vFile[_sOff] ) | (uint32_t( _vFile[_sOff+1] ) << 8) | (uint32_t( _vFile[_sOff+2] ) << 16) | (uint32_t( _vFile[_sOff+3] ) << 24);
	}

	/**
	 * Writes a DWORD into a file image.
	 *
	 * \param _vFile The file.
	 * \param _sOff The offset.
	 * \param _ui32Val The value.
	 **/
	void CPeResources::Wr32( std::vector<uint8_t> &_vFile, size_t _sOff, uint32_t _ui32Val ) {
		if ( _sOff > _vFile.size() || _vFile.size() - _sOff < 4 ) { return; }
		for ( size_t I = 0; I < 4; ++I ) { _vFile[_sOff+I] = uint8_t( _ui32Val >> (I * 8) ); }
	}

	/**
	 * Rounds a value up to a power-of-two alignment.
	 *
	 * \param _ui64Value The value.
	 * \param _ui64Align The alignment (values below 1 are treated as 1).
	 * \return Returns the aligned value.
	 **/
	uint64_t CPeResources::AlignUp( uint64_t _ui64Value, uint64_t _ui64Align ) {
		if ( _ui64Align <= 1 ) { return _ui64Value; }
		return (_ui64Value + _ui64Align - 1) / _ui64Align * _ui64Align;
	}

}	// namespace mx
