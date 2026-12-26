#include "MXPeDotNet.h"

#include "../Utilities/MXHashes.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>

namespace mx {

	namespace {

		typedef CPeDotNet												C;

		struct MX_COL {
			uint8_t														ui8Type;
			uint8_t														ui8Arg;
		};

		constexpr uint8_t												U16 = C::MX_CT_U16;
		constexpr uint8_t												U32 = C::MX_CT_U32;
		constexpr uint8_t												STR = C::MX_CT_STRING;
		constexpr uint8_t												GUI = C::MX_CT_GUID;
		constexpr uint8_t												BLB = C::MX_CT_BLOB;
		constexpr uint8_t												TBL = C::MX_CT_TABLE;
		constexpr uint8_t												COD = C::MX_CT_CODED;

		const uint8_t													g_ui8Columns[C::MX_T_KNOWN] = {
			5, 3, 6, 1, 3, 1, 6, 1, 3, 2, 3, 3, 3, 2, 3, 3,
			2, 1, 2, 1, 3, 2, 1, 3, 3, 3, 1, 1, 4, 2, 2, 1,
			9, 1, 3, 9, 2, 4, 3, 5, 4, 2, 4, 2, 2,
		};

		const MX_COL													g_cSchema[C::MX_T_KNOWN][9] = {
			{ { U16, 0 }, { STR, 0 }, { GUI, 0 }, { GUI, 0 }, { GUI, 0 } },
			{ { COD, C::MX_CI_RESOLUTIONSCOPE }, { STR, 0 }, { STR, 0 } },
			{ { U32, 0 }, { STR, 0 }, { STR, 0 }, { COD, C::MX_CI_TYPEDEFORREF }, { TBL, C::MX_T_FIELD }, { TBL, C::MX_T_METHODDEF } },
			{ { TBL, C::MX_T_FIELD } },
			{ { U16, 0 }, { STR, 0 }, { BLB, 0 } },
			{ { TBL, C::MX_T_METHODDEF } },
			{ { U32, 0 }, { U16, 0 }, { U16, 0 }, { STR, 0 }, { BLB, 0 }, { TBL, C::MX_T_PARAM } },
			{ { TBL, C::MX_T_PARAM } },
			{ { U16, 0 }, { U16, 0 }, { STR, 0 } },
			{ { TBL, C::MX_T_TYPEDEF }, { COD, C::MX_CI_TYPEDEFORREF } },
			{ { COD, C::MX_CI_MEMBERREFPARENT }, { STR, 0 }, { BLB, 0 } },
			{ { U16, 0 }, { COD, C::MX_CI_HASCONSTANT }, { BLB, 0 } },
			{ { COD, C::MX_CI_HASCUSTOMATTRIBUTE }, { COD, C::MX_CI_CUSTOMATTRIBUTETYPE }, { BLB, 0 } },
			{ { COD, C::MX_CI_HASFIELDMARSHAL }, { BLB, 0 } },
			{ { U16, 0 }, { COD, C::MX_CI_HASDECLSECURITY }, { BLB, 0 } },
			{ { U16, 0 }, { U32, 0 }, { TBL, C::MX_T_TYPEDEF } },
			{ { U32, 0 }, { TBL, C::MX_T_FIELD } },
			{ { BLB, 0 } },
			{ { TBL, C::MX_T_TYPEDEF }, { TBL, C::MX_T_EVENT } },
			{ { TBL, C::MX_T_EVENT } },
			{ { U16, 0 }, { STR, 0 }, { COD, C::MX_CI_TYPEDEFORREF } },
			{ { TBL, C::MX_T_TYPEDEF }, { TBL, C::MX_T_PROPERTY } },
			{ { TBL, C::MX_T_PROPERTY } },
			{ { U16, 0 }, { STR, 0 }, { BLB, 0 } },
			{ { U16, 0 }, { TBL, C::MX_T_METHODDEF }, { COD, C::MX_CI_HASSEMANTICS } },
			{ { TBL, C::MX_T_TYPEDEF }, { COD, C::MX_CI_METHODDEFORREF }, { COD, C::MX_CI_METHODDEFORREF } },
			{ { STR, 0 } },
			{ { BLB, 0 } },
			{ { U16, 0 }, { COD, C::MX_CI_MEMBERFORWARDED }, { STR, 0 }, { TBL, C::MX_T_MODULEREF } },
			{ { U32, 0 }, { TBL, C::MX_T_FIELD } },
			{ { U32, 0 }, { U32, 0 } },
			{ { U32, 0 } },
			{ { U32, 0 }, { U16, 0 }, { U16, 0 }, { U16, 0 }, { U16, 0 }, { U32, 0 }, { BLB, 0 }, { STR, 0 }, { STR, 0 } },
			{ { U32, 0 } },
			{ { U32, 0 }, { U32, 0 }, { U32, 0 } },
			{ { U16, 0 }, { U16, 0 }, { U16, 0 }, { U16, 0 }, { U32, 0 }, { BLB, 0 }, { STR, 0 }, { STR, 0 }, { BLB, 0 } },
			{ { U32, 0 }, { TBL, C::MX_T_ASSEMBLYREF } },
			{ { U32, 0 }, { U32, 0 }, { U32, 0 }, { TBL, C::MX_T_ASSEMBLYREF } },
			{ { U32, 0 }, { STR, 0 }, { BLB, 0 } },
			{ { U32, 0 }, { U32, 0 }, { STR, 0 }, { STR, 0 }, { COD, C::MX_CI_IMPLEMENTATION } },
			{ { U32, 0 }, { U32, 0 }, { STR, 0 }, { COD, C::MX_CI_IMPLEMENTATION } },
			{ { TBL, C::MX_T_TYPEDEF }, { TBL, C::MX_T_TYPEDEF } },
			{ { U16, 0 }, { U16, 0 }, { COD, C::MX_CI_TYPEORMETHODDEF }, { STR, 0 } },
			{ { COD, C::MX_CI_METHODDEFORREF }, { BLB, 0 } },
			{ { TBL, C::MX_T_GENERICPARAM }, { COD, C::MX_CI_TYPEDEFORREF } },
		};

		constexpr uint8_t												NA = 0xFF;

		const uint8_t													g_ui8CodedBits[C::MX_CI_TOTAL] = { 2, 2, 5, 1, 2, 3, 1, 1, 1, 2, 3, 2, 1 };

		const uint8_t													g_ui8CodedCount[C::MX_CI_TOTAL] = { 3, 3, 22, 2, 3, 5, 2, 2, 2, 3, 5, 4, 2 };

		const uint8_t													g_ui8CodedTables[C::MX_CI_TOTAL][22] = {
			{ C::MX_T_TYPEDEF, C::MX_T_TYPEREF, C::MX_T_TYPESPEC },
			{ C::MX_T_FIELD, C::MX_T_PARAM, C::MX_T_PROPERTY },
			{ C::MX_T_METHODDEF, C::MX_T_FIELD, C::MX_T_TYPEREF, C::MX_T_TYPEDEF, C::MX_T_PARAM, C::MX_T_INTERFACEIMPL, C::MX_T_MEMBERREF, C::MX_T_MODULE,
				C::MX_T_DECLSECURITY, C::MX_T_PROPERTY, C::MX_T_EVENT, C::MX_T_STANDALONESIG, C::MX_T_MODULEREF, C::MX_T_TYPESPEC, C::MX_T_ASSEMBLY, C::MX_T_ASSEMBLYREF,
				C::MX_T_FILE, C::MX_T_EXPORTEDTYPE, C::MX_T_MANIFESTRESOURCE, C::MX_T_GENERICPARAM, C::MX_T_GENERICPARAMCONSTRAINT, C::MX_T_METHODSPEC },
			{ C::MX_T_FIELD, C::MX_T_PARAM },
			{ C::MX_T_TYPEDEF, C::MX_T_METHODDEF, C::MX_T_ASSEMBLY },
			{ C::MX_T_TYPEDEF, C::MX_T_TYPEREF, C::MX_T_MODULEREF, C::MX_T_METHODDEF, C::MX_T_TYPESPEC },
			{ C::MX_T_EVENT, C::MX_T_PROPERTY },
			{ C::MX_T_METHODDEF, C::MX_T_MEMBERREF },
			{ C::MX_T_FIELD, C::MX_T_METHODDEF },
			{ C::MX_T_FILE, C::MX_T_ASSEMBLYREF, C::MX_T_EXPORTEDTYPE },
			{ NA, NA, C::MX_T_METHODDEF, C::MX_T_MEMBERREF, NA },
			{ C::MX_T_MODULE, C::MX_T_MODULEREF, C::MX_T_ASSEMBLYREF, C::MX_T_TYPEREF },
			{ C::MX_T_TYPEDEF, C::MX_T_METHODDEF },
		};

		const C::MX_TABLE												g_tEmpty;

		constexpr uint32_t												MAX_METADATA = 64 * 1024 * 1024;

		constexpr uint32_t												MAX_DEPTH = 24;

		uint16_t														Le16( const uint8_t * _pui8P ) { return uint16_t( _pui8P[0] | (_pui8P[1] << 8) ); }

		uint32_t														Le32( const uint8_t * _pui8P ) { return uint32_t( _pui8P[0] ) | (uint32_t( _pui8P[1] ) << 8) | (uint32_t( _pui8P[2] ) << 16) | (uint32_t( _pui8P[3] ) << 24); }

		uint64_t														Le64( const uint8_t * _pui8P ) { return uint64_t( Le32( _pui8P ) ) | (uint64_t( Le32( _pui8P + 4 ) ) << 32); }

		bool															Compressed( const uint8_t * _pui8Data, size_t _sSize, size_t &_sPos, uint32_t &_ui32Value ) {
			if ( _sPos >= _sSize ) { return false; }
			const uint8_t ui8B = _pui8Data[_sPos];
			if ( (ui8B & 0x80) == 0 ) {
				_ui32Value = ui8B;
				_sPos += 1;
				return true;
			}
			if ( (ui8B & 0xC0) == 0x80 ) {
				if ( _sPos + 2 > _sSize ) { return false; }
				_ui32Value = (uint32_t( ui8B & 0x3F ) << 8) | _pui8Data[_sPos+1];
				_sPos += 2;
				return true;
			}
			if ( (ui8B & 0xE0) == 0xC0 ) {
				if ( _sPos + 4 > _sSize ) { return false; }
				_ui32Value = (uint32_t( ui8B & 0x1F ) << 24) | (uint32_t( _pui8Data[_sPos+1] ) << 16) | (uint32_t( _pui8Data[_sPos+2] ) << 8) | _pui8Data[_sPos+3];
				_sPos += 4;
				return true;
			}
			return false;
		}

		bool															CompressedSigned( const uint8_t * _pui8Data, size_t _sSize, size_t &_sPos, int32_t &_i32Value ) {
			const size_t sStart = _sPos;
			uint32_t ui32V = 0;
			if ( !Compressed( _pui8Data, _sSize, _sPos, ui32V ) ) { return false; }
			const size_t sLen = _sPos - sStart;
			const uint32_t ui32Bits = sLen == 1 ? 7 : (sLen == 2 ? 14 : 29);
			const bool bNeg = (ui32V & 1) != 0;
			ui32V >>= 1;
			if ( bNeg ) { ui32V |= ~((1U << (ui32Bits - 1)) - 1); }
			_i32Value = int32_t( ui32V );
			return true;
		}

		std::wstring													Utf8ToWide( const uint8_t * _pui8Data, size_t _sLen ) {
			std::wstring wsRet;
			wsRet.reserve( _sLen );
			size_t I = 0;
			while ( I < _sLen ) {
				const uint8_t ui8B = _pui8Data[I];
				uint32_t ui32Cp = 0xFFFD;
				size_t sExtra = 0;
				if ( ui8B < 0x80 ) { ui32Cp = ui8B; }
				else if ( (ui8B & 0xE0) == 0xC0 ) {
					ui32Cp = ui8B & 0x1F;
					sExtra = 1;
				}
				else if ( (ui8B & 0xF0) == 0xE0 ) {
					ui32Cp = ui8B & 0x0F;
					sExtra = 2;
				}
				else if ( (ui8B & 0xF8) == 0xF0 ) {
					ui32Cp = ui8B & 0x07;
					sExtra = 3;
				}
				++I;
				bool bOk = ui8B < 0x80 || sExtra != 0;
				for ( size_t J = 0; J < sExtra; ++J ) {
					if ( I >= _sLen || (_pui8Data[I] & 0xC0) != 0x80 ) {
						bOk = false;
						break;
					}
					ui32Cp = (ui32Cp << 6) | (_pui8Data[I] & 0x3F);
					++I;
				}
				if ( !bOk || ui32Cp > 0x10FFFF ) { ui32Cp = 0xFFFD; }
				if ( ui32Cp >= 0x10000 && sizeof( wchar_t ) == 2 ) {
					ui32Cp -= 0x10000;
					wsRet.push_back( wchar_t( 0xD800 + (ui32Cp >> 10) ) );
					wsRet.push_back( wchar_t( 0xDC00 + (ui32Cp & 0x3FF) ) );
				}
				else { wsRet.push_back( wchar_t( ui32Cp ) ); }
			}
			return wsRet;
		}

		std::wstring													Dec( uint64_t _ui64Value ) { return std::to_wstring( _ui64Value ); }

		std::wstring													Joined( const std::vector<std::wstring> &_vParts, const std::wstring &_wsSep ) {
			std::wstring wsRet;
			for ( size_t I = 0; I < _vParts.size(); ++I ) {
				if ( I ) { wsRet += _wsSep; }
				wsRet += _vParts[I];
			}
			return wsRet;
		}

		std::wstring													Comma() { return _DEC_WS_43865999___; }

		std::wstring													StripArity( const std::wstring &_wsName ) {
			const size_t sTick = _wsName.find( L'`' );
			return sTick == std::wstring::npos ? _wsName : _wsName.substr( 0, sTick );
		}

		std::vector<std::wstring>										Split( const std::wstring &_wsList ) {
			std::vector<std::wstring> vRet( 1 );
			for ( wchar_t wcC : _wsList ) {
				if ( wcC == L',' ) { vRet.emplace_back(); }
				else { vRet.back().push_back( wcC ); }
			}
			return vRet;
		}

		uint8_t															PtrTable( uint8_t _ui8Target ) {
			switch ( _ui8Target ) {
				case C::MX_T_FIELD : { return C::MX_T_FIELDPTR; }
				case C::MX_T_METHODDEF : { return C::MX_T_METHODPTR; }
				case C::MX_T_PARAM : { return C::MX_T_PARAMPTR; }
				case C::MX_T_EVENT : { return C::MX_T_EVENTPTR; }
				case C::MX_T_PROPERTY : { return C::MX_T_PROPERTYPTR; }
				default : { return NA; }
			}
		}

		std::wstring													Access( uint32_t _ui32Access ) {
			switch ( _ui32Access & 7 ) {
				case 1 : { return _DEC_WS_D206C1D1_private; }
				case 2 : { return _DEC_WS_C3FCFF2D_private_protected; }
				case 3 : { return _DEC_WS_0BF31D03_internal; }
				case 4 : { return _DEC_WS_6C7E68B2_protected; }
				case 5 : { return _DEC_WS_ACD46325_protected_internal; }
				case 6 : { return _DEC_WS_3BB42E1D_public; }
				default : { return _DEC_WS_12B7F38D_compilercontrolled; }
			}
		}

	}	// namespace

	// == Functions.
	/**
	 * Decodes the .NET parts of a PE file.
	 *
	 * \param _poPe The PE file, which must remain valid while this object is used.
	 * \return Returns true if a CLI header was found.
	 **/
	bool CPeDotNet::Load( const CPeObject &_poPe ) {
		(*this) = CPeDotNet();
		m_ppoPe = &_poPe;
		const auto & vDirs = _poPe.DataDirectory();
		if ( vDirs.size() <= MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR ) { return false; }
		const uint32_t ui32Rva = vDirs[MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress;
		const uint32_t ui32Size = vDirs[MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].Size;
		if ( !ui32Rva || !ui32Size ) { return false; }
		uint8_t ui8Hdr[72] = {};
		if ( !ReadRva( ui32Rva, ui8Hdr, 72 ) ) {
			m_bPresent = true;
			AddFinding( MX_S_ERROR, _DEC_WS_591ADFA3_The_CLI_header_lies_outside_the_file_ );
			return true;
		}
		m_bPresent = true;
		uint64_t ui64Off = 0;
		if ( _poPe.RvaToFileOffset( ui32Rva, ui64Off ) ) { m_chHeader.ui64Offset = ui64Off; }
		m_chHeader.ui32Cb = Le32( ui8Hdr );
		m_chHeader.ui16Major = Le16( ui8Hdr + 4 );
		m_chHeader.ui16Minor = Le16( ui8Hdr + 6 );
		auto fDir = [&]( size_t _sOff, MX_DIR &_dDir ) {
			_dDir.ui32Rva = Le32( ui8Hdr + _sOff );
			_dDir.ui32Size = Le32( ui8Hdr + _sOff + 4 );
		};
		fDir( 8, m_chHeader.dMetaData );
		m_chHeader.ui32Flags = Le32( ui8Hdr + 16 );
		m_chHeader.ui32EntryPoint = Le32( ui8Hdr + 20 );
		fDir( 24, m_chHeader.dResources );
		fDir( 32, m_chHeader.dStrongName );
		fDir( 40, m_chHeader.dCodeManager );
		fDir( 48, m_chHeader.dVTableFixups );
		fDir( 56, m_chHeader.dExportJumps );
		fDir( 64, m_chHeader.dManagedNative );
		if ( m_chHeader.ui32Cb < 72 ) { AddFinding( MX_S_WARNING, _DEC_WS_207BE865_The_CLI_header_declares_a_size_of_ + Dec( m_chHeader.ui32Cb ) + _DEC_WS_13BAF728__bytes__72_are_expected_ ); }

		if ( !m_chHeader.dMetaData.ui32Rva || m_chHeader.dMetaData.ui32Size < 16 ) {
			AddFinding( MX_S_ERROR, _DEC_WS_9DDA41F6_The_CLI_header_has_no_metadata_directory_ );
			ParseExtras();
			return true;
		}
		const uint32_t ui32Meta = std::min<uint32_t>( m_chHeader.dMetaData.ui32Size, MAX_METADATA );
		if ( ui32Meta < m_chHeader.dMetaData.ui32Size ) { AddFinding( MX_S_WARNING, _DEC_WS_0946FEBE_The_metadata_is_larger_than_64_MiB__only_the_first_64_MiB_were_decoded_ ); }
		try {
			m_vMeta.resize( ui32Meta );
		}
		catch ( ... ) {
			m_vMeta.clear();
			AddFinding( MX_S_ERROR, _DEC_WS_D5A3C70A_There_is_not_enough_memory_to_read_the_metadata_ );
			return true;
		}
		if ( !ReadRva( m_chHeader.dMetaData.ui32Rva, m_vMeta.data(), ui32Meta ) ) {
			m_vMeta.clear();
			AddFinding( MX_S_ERROR, _DEC_WS_8CF3BF73_The_metadata_lies_outside_the_file_ );
			ParseExtras();
			return true;
		}
		if ( _poPe.RvaToFileOffset( m_chHeader.dMetaData.ui32Rva, ui64Off ) ) { m_ui64MetaOffset = ui64Off; }
		if ( ParseRoot() ) {
			size_t sTables = SIZE_MAX;
			for ( size_t I = 0; I < m_vStreams.size(); ++I ) {
				if ( !m_vStreams[I].bValid ) { continue; }
				const std::wstring & wsN = m_vStreams[I].wsName;
				if ( (wsN == _DEC_WS_48CD39A5___ || wsN == _DEC_WS_BAAF39EB___) && sTables == SIZE_MAX ) {
					sTables = I;
					m_bUncompressed = wsN == _DEC_WS_BAAF39EB___;
				}
				else if ( wsN == _DEC_WS_F49036CB__Strings && m_sStrings == SIZE_MAX ) { m_sStrings = I; }
				else if ( wsN == _DEC_WS_F0E488F4__US && m_sUs == SIZE_MAX ) { m_sUs = I; }
				else if ( wsN == _DEC_WS_7CFD5FD3__GUID && m_sGuid == SIZE_MAX ) { m_sGuid = I; }
				else if ( wsN == _DEC_WS_714A7727__Blob && m_sBlob == SIZE_MAX ) { m_sBlob = I; }
			}
			for ( size_t I = 0; I < m_vStreams.size(); ++I ) {
				for ( size_t J = 0; J < I; ++J ) {
					if ( m_vStreams[J].wsName == m_vStreams[I].wsName ) {
						AddFinding( MX_S_WARNING, _DEC_WS_602F7A87_The_stream____ + m_vStreams[I].wsName + _DEC_WS_9FD36FF1_____appears_more_than_once__the_first_one_is_used_here___Duplicate_streams_are_a_common_obfuscation_trick_ );
						break;
					}
				}
			}
			if ( sTables == SIZE_MAX ) { AddFinding( MX_S_ERROR, _DEC_WS_3EA7C6F8_The_metadata_has_no_tables_stream___________or___________ ); }
			else if ( ParseTables( sTables ) ) {
				m_bTables = true;
				BuildMaps();
				ParseResources();
			}
		}
		ParseExtras();
		return true;
	}

	/**
	 * Gets a table.
	 *
	 * \param _ui8Table The table (MX_TABLE_ID).
	 * \return Returns the table (empty if the ID is out of range).
	 **/
	const CPeDotNet::MX_TABLE & CPeDotNet::Table( uint8_t _ui8Table ) const { return _ui8Table < MX_T_MAX ? m_tTables[_ui8Table] : g_tEmpty; }

	/**
	 * Gets a value of a row.
	 *
	 * \param _ui8Table The table (MX_TABLE_ID).
	 * \param _ui32Row The 1-based row.
	 * \param _sColumn The column.
	 * \return Returns the value, or 0 if out of range.
	 **/
	uint32_t CPeDotNet::Value( uint8_t _ui8Table, uint32_t _ui32Row, size_t _sColumn ) const {
		if ( _ui8Table >= MX_T_KNOWN || !_ui32Row ) { return 0; }
		const MX_TABLE & tTable = m_tTables[_ui8Table];
		const size_t sCols = g_ui8Columns[_ui8Table];
		if ( _ui32Row > tTable.ui32Rows || _sColumn >= sCols ) { return 0; }
		const size_t sIdx = size_t( _ui32Row - 1 ) * sCols + _sColumn;
		return sIdx < tTable.vData.size() ? tTable.vData[sIdx] : 0;
	}

	/**
	 * Gets a cell as text.
	 *
	 * \param _ui8Table The table (MX_TABLE_ID).
	 * \param _ui32Row The 1-based row.
	 * \param _sColumn The column.
	 * \return Returns the text.
	 **/
	std::wstring CPeDotNet::CellText( uint8_t _ui8Table, uint32_t _ui32Row, size_t _sColumn ) const {
		uint8_t ui8Arg = 0;
		const uint8_t ui8Type = ColumnType( _ui8Table, _sColumn, ui8Arg );
		const uint32_t ui32V = Value( _ui8Table, _ui32Row, _sColumn );
		switch ( ui8Type ) {
			case MX_CT_U16 : { return Hex( ui32V, 4 ); }
			case MX_CT_U32 : { return Hex( ui32V, 8 ); }
			case MX_CT_STRING : { return String( ui32V ); }
			case MX_CT_GUID : { return ui32V ? GuidText( ui32V ) : std::wstring( _DEC_WS_25CBFC4F_null ); }
			case MX_CT_BLOB : {
				std::vector<uint8_t> vBlob;
				if ( !Blob( ui32V, vBlob ) ) { return Hex( ui32V, 4 ) + _DEC_WS_8D2FF9CF___invalid_; }
				std::wstring wsRet = Hex( ui32V, 4 ) + _DEC_WS_28E4BE21___ + Dec( vBlob.size() ) + _DEC_WS_C7D8C2C4__;
				for ( size_t I = 0; I < vBlob.size() && I < 12; ++I ) {
					wsRet.push_back( L' ' );
					wsRet += Hex( vBlob[I], 2 ).substr( 2 );
				}
				if ( vBlob.size() > 12 ) { wsRet += _DEC_WS_2F26EA7A_____; }
				return wsRet;
			}
			case MX_CT_TABLE : {
				if ( !ui32V ) { return _DEC_WS_25CBFC4F_null; }
				std::wstring wsRet = TableName( ui8Arg ) + _DEC_WS_2EBB67F1__ + Dec( ui32V ) + _DEC_WS_C7D8C2C4__;
				const std::wstring wsName = RowName( ui8Arg, ui32V );
				if ( wsName.size() ) { wsRet += std::wstring( 1, L' ' ) + wsName; }
				return wsRet;
			}
			case MX_CT_CODED : {
				const uint32_t ui32Token = CodedToken( ui8Arg, ui32V );
				if ( !ui32Token ) { return ui32V ? Hex( ui32V, 4 ) + _DEC_WS_8D2FF9CF___invalid_ : std::wstring( _DEC_WS_25CBFC4F_null ); }
				if ( !(ui32Token & 0xFFFFFF) ) { return TableName( uint8_t( ui32Token >> 24 ) ) + _DEC_WS_B05382D5__0__null; }
				std::wstring wsRet = TableName( uint8_t( ui32Token >> 24 ) ) + _DEC_WS_2EBB67F1__ + Dec( ui32Token & 0xFFFFFF ) + _DEC_WS_C7D8C2C4__;
				const std::wstring wsName = RowName( uint8_t( ui32Token >> 24 ), ui32Token & 0xFFFFFF );
				if ( wsName.size() ) { wsRet += std::wstring( 1, L' ' ) + wsName; }
				return wsRet;
			}
			default : { return std::wstring(); }
		}
	}

	/**
	 * Gets a short description of a row (for example the full name of a type).
	 *
	 * \param _ui8Table The table (MX_TABLE_ID).
	 * \param _ui32Row The 1-based row.
	 * \return Returns the description.
	 **/
	std::wstring CPeDotNet::RowName( uint8_t _ui8Table, uint32_t _ui32Row ) const {
		if ( !_ui32Row || _ui32Row > Rows( _ui8Table ) ) { return std::wstring(); }
		const std::wstring wsSep = _DEC_WS_A27C1534___;
		switch ( _ui8Table ) {
			case MX_T_MODULE : {}
			case MX_T_MODULEREF : { return String( Value( _ui8Table, _ui32Row, _ui8Table == MX_T_MODULE ? 1 : 0 ) ); }
			case MX_T_TYPEREF : { return TypeRefName( _ui32Row, 0 ); }
			case MX_T_TYPEDEF : { return TypeDefName( _ui32Row, true ); }
			case MX_T_TYPESPEC : { return TypeName( (uint32_t( MX_T_TYPESPEC ) << 24) | _ui32Row ); }
			case MX_T_FIELD : {
				const uint32_t ui32Owner = FieldOwner( _ui32Row );
				return (ui32Owner ? TypeDefName( ui32Owner, true ) + wsSep : std::wstring()) + String( Value( MX_T_FIELD, _ui32Row, 1 ) );
			}
			case MX_T_METHODDEF : {
				const uint32_t ui32Owner = MethodOwner( _ui32Row );
				return (ui32Owner ? TypeDefName( ui32Owner, true ) + wsSep : std::wstring()) + String( Value( MX_T_METHODDEF, _ui32Row, 3 ) );
			}
			case MX_T_PARAM : { return String( Value( MX_T_PARAM, _ui32Row, 2 ) ); }
			case MX_T_MEMBERREF : {
				const uint32_t ui32Parent = CodedToken( MX_CI_MEMBERREFPARENT, Value( MX_T_MEMBERREF, _ui32Row, 0 ) );
				std::wstring wsOwner;
				if ( (ui32Parent >> 24) == MX_T_METHODDEF ) { wsOwner = RowName( MX_T_METHODDEF, ui32Parent & 0xFFFFFF ); }
				else if ( (ui32Parent >> 24) == MX_T_MODULEREF ) { wsOwner = RowName( MX_T_MODULEREF, ui32Parent & 0xFFFFFF ); }
				else if ( ui32Parent ) { wsOwner = TypeName( ui32Parent ); }
				return (wsOwner.size() ? wsOwner + wsSep : std::wstring()) + String( Value( MX_T_MEMBERREF, _ui32Row, 1 ) );
			}
			case MX_T_EVENT : { return String( Value( MX_T_EVENT, _ui32Row, 1 ) ); }
			case MX_T_PROPERTY : { return String( Value( MX_T_PROPERTY, _ui32Row, 1 ) ); }
			case MX_T_ASSEMBLY : { return AssemblyName(); }
			case MX_T_ASSEMBLYREF : { return AssemblyRefName( _ui32Row ); }
			case MX_T_FILE : { return String( Value( MX_T_FILE, _ui32Row, 1 ) ); }
			case MX_T_EXPORTEDTYPE : {
				const std::wstring wsNs = String( Value( MX_T_EXPORTEDTYPE, _ui32Row, 3 ) );
				return (wsNs.size() ? wsNs + std::wstring( 1, L'.' ) : std::wstring()) + String( Value( MX_T_EXPORTEDTYPE, _ui32Row, 2 ) );
			}
			case MX_T_MANIFESTRESOURCE : { return String( Value( MX_T_MANIFESTRESOURCE, _ui32Row, 2 ) ); }
			case MX_T_GENERICPARAM : { return String( Value( MX_T_GENERICPARAM, _ui32Row, 3 ) ); }
			case MX_T_METHODSPEC : { return MethodTokenText( (uint32_t( MX_T_METHODSPEC ) << 24) | _ui32Row ); }
			case MX_T_CUSTOMATTRIBUTE : {
				const uint32_t ui32Ctor = CodedToken( MX_CI_CUSTOMATTRIBUTETYPE, Value( MX_T_CUSTOMATTRIBUTE, _ui32Row, 1 ) );
				if ( (ui32Ctor >> 24) == MX_T_METHODDEF ) { return TypeDefName( MethodOwner( ui32Ctor & 0xFFFFFF ), true ); }
				if ( (ui32Ctor >> 24) == MX_T_MEMBERREF ) {
					const uint32_t ui32Parent = CodedToken( MX_CI_MEMBERREFPARENT, Value( MX_T_MEMBERREF, ui32Ctor & 0xFFFFFF, 0 ) );
					return TypeName( ui32Parent );
				}
				return std::wstring();
			}
			case MX_T_INTERFACEIMPL : { return TypeName( CodedToken( MX_CI_TYPEDEFORREF, Value( MX_T_INTERFACEIMPL, _ui32Row, 1 ) ) ); }
			case MX_T_STANDALONESIG : { return SignatureText( Value( MX_T_STANDALONESIG, _ui32Row, 0 ), MX_CONTEXT() ); }
			default : { return std::wstring(); }
		}
	}

	/**
	 * Gets a string from #Strings.
	 *
	 * \param _ui32Index The index.
	 * \return Returns the string.
	 **/
	std::wstring CPeDotNet::String( uint32_t _ui32Index ) const {
		if ( m_sStrings >= m_vStreams.size() ) { return std::wstring(); }
		const MX_STREAM & sS = m_vStreams[m_sStrings];
		if ( _ui32Index >= sS.ui32Size ) { return std::wstring(); }
		const uint8_t * pui8Base = m_vMeta.data() + sS.ui32Offset;
		size_t sLen = 0;
		const size_t sMax = std::min<size_t>( sS.ui32Size - _ui32Index, 4096 );
		while ( sLen < sMax && pui8Base[_ui32Index+sLen] ) { ++sLen; }
		return Utf8ToWide( pui8Base + _ui32Index, sLen );
	}

	/**
	 * Gets a string from #US.
	 *
	 * \param _ui32Index The index.
	 * \param _bValid Receives true if the index is valid.
	 * \return Returns the string.
	 **/
	std::wstring CPeDotNet::UserString( uint32_t _ui32Index, bool &_bValid ) const {
		_bValid = false;
		if ( m_sUs >= m_vStreams.size() ) { return std::wstring(); }
		const MX_STREAM & sS = m_vStreams[m_sUs];
		const uint8_t * pui8Base = m_vMeta.data() + sS.ui32Offset;
		size_t sPos = _ui32Index;
		uint32_t ui32Len = 0;
		if ( !Compressed( pui8Base, sS.ui32Size, sPos, ui32Len ) || sPos + ui32Len > sS.ui32Size ) { return std::wstring(); }
		_bValid = true;
		std::wstring wsRet;
		const uint32_t ui32Chars = ui32Len / 2;
		wsRet.reserve( ui32Chars );
		for ( uint32_t I = 0; I < ui32Chars; ++I ) { wsRet.push_back( wchar_t( Le16( pui8Base + sPos + I * 2 ) ) ); }
		return wsRet;
	}

	/**
	 * Gets a GUID from #GUID.
	 *
	 * \param _ui32Index The 1-based index.
	 * \return Returns the GUID as text, or an empty string.
	 **/
	std::wstring CPeDotNet::GuidText( uint32_t _ui32Index ) const {
		if ( !_ui32Index || m_sGuid >= m_vStreams.size() ) { return std::wstring(); }
		const MX_STREAM & sS = m_vStreams[m_sGuid];
		const uint64_t ui64Off = uint64_t( _ui32Index - 1 ) * 16;
		if ( ui64Off + 16 > sS.ui32Size ) { return std::wstring(); }
		const uint8_t * pui8G = m_vMeta.data() + sS.ui32Offset + size_t( ui64Off );
		auto fHex = [&]( uint64_t _ui64V, uint32_t _ui32Digits ) { return Hex( _ui64V, _ui32Digits ).substr( 2 ); };
		std::wstring wsRet( 1, L'{' );
		wsRet += fHex( Le32( pui8G ), 8 ) + std::wstring( 1, L'-' ) + fHex( Le16( pui8G + 4 ), 4 ) + std::wstring( 1, L'-' ) + fHex( Le16( pui8G + 6 ), 4 ) + std::wstring( 1, L'-' );
		for ( size_t I = 8; I < 16; ++I ) {
			if ( I == 10 ) { wsRet.push_back( L'-' ); }
			wsRet += fHex( pui8G[I], 2 );
		}
		wsRet.push_back( L'}' );
		return wsRet;
	}

	/**
	 * Gets a blob from #Blob.
	 *
	 * \param _ui32Index The index.
	 * \param _vBlob Receives the bytes.
	 * \return Returns true if the index is valid.
	 **/
	bool CPeDotNet::Blob( uint32_t _ui32Index, std::vector<uint8_t> &_vBlob ) const {
		_vBlob.clear();
		if ( m_sBlob >= m_vStreams.size() ) { return false; }
		const MX_STREAM & sS = m_vStreams[m_sBlob];
		const uint8_t * pui8Base = m_vMeta.data() + sS.ui32Offset;
		size_t sPos = _ui32Index;
		uint32_t ui32Len = 0;
		if ( !Compressed( pui8Base, sS.ui32Size, sPos, ui32Len ) || sPos + ui32Len > sS.ui32Size ) { return false; }
		_vBlob.assign( pui8Base + sPos, pui8Base + sPos + ui32Len );
		return true;
	}

	/**
	 * Gets the bytes of a stream.
	 *
	 * \param _wsName The stream name.
	 * \param _ui32Size Receives the size.
	 * \return Returns the bytes, or nullptr.
	 **/
	const uint8_t * CPeDotNet::StreamData( const std::wstring &_wsName, uint32_t &_ui32Size ) const {
		_ui32Size = 0;
		for ( const auto & aS : m_vStreams ) {
			if ( aS.bValid && aS.wsName == _wsName ) {
				_ui32Size = aS.ui32Size;
				return m_vMeta.data() + aS.ui32Offset;
			}
		}
		return nullptr;
	}

	/**
	 * Gets the full name of a type token (TypeDef, TypeRef, or TypeSpec).
	 *
	 * \param _ui32Token The token.
	 * \return Returns the name.
	 **/
	std::wstring CPeDotNet::TypeName( uint32_t _ui32Token ) const {
		const uint32_t ui32Row = _ui32Token & 0xFFFFFF;
		switch ( _ui32Token >> 24 ) {
			case MX_T_TYPEDEF : { return TypeDefName( ui32Row, true ); }
			case MX_T_TYPEREF : { return TypeRefName( ui32Row, 0 ); }
			case MX_T_TYPESPEC : {
				std::vector<uint8_t> vSig;
				if ( !Blob( Value( MX_T_TYPESPEC, ui32Row, 0 ), vSig ) ) { return std::wstring(); }
				size_t sPos = 0;
				return SigType( vSig.data(), vSig.size(), sPos, MX_CONTEXT(), 1 );
			}
			default : { return std::wstring(); }
		}
	}

	/**
	 * Gets the full name of a TypeDef.
	 *
	 * \param _ui32Row The 1-based row.
	 * \param _bNamespace True to include the namespace.
	 * \return Returns the name.
	 **/
	std::wstring CPeDotNet::TypeDefName( uint32_t _ui32Row, bool _bNamespace ) const {
		if ( !_ui32Row || _ui32Row > Rows( MX_T_TYPEDEF ) ) { return std::wstring(); }
		std::wstring wsRet;
		uint32_t ui32Cur = _ui32Row;
		for ( uint32_t I = 0; I < 16 && ui32Cur; ++I ) {
			std::wstring wsName = StripArity( String( Value( MX_T_TYPEDEF, ui32Cur, 1 ) ) );
			const std::vector<std::wstring> vGp = GenericParams( MX_T_TYPEDEF, ui32Cur );
			const uint32_t ui32Outer = EnclosingType( ui32Cur );
			std::vector<std::wstring> vOwn = vGp;
			if ( ui32Outer ) {
				const size_t sOuter = GenericParams( MX_T_TYPEDEF, ui32Outer ).size();
				vOwn.erase( vOwn.begin(), vOwn.begin() + std::min( sOuter, vOwn.size() ) );
			}
			if ( vOwn.size() ) { wsName += std::wstring( 1, L'<' ) + Joined( vOwn, Comma() ) + std::wstring( 1, L'>' ); }
			wsRet = wsRet.empty() ? wsName : wsName + std::wstring( 1, L'.' ) + wsRet;
			if ( !ui32Outer || ui32Outer == ui32Cur ) {
				if ( _bNamespace ) {
					const std::wstring wsNs = String( Value( MX_T_TYPEDEF, ui32Cur, 2 ) );
					if ( wsNs.size() ) { wsRet = wsNs + std::wstring( 1, L'.' ) + wsRet; }
				}
				break;
			}
			ui32Cur = ui32Outer;
		}
		return wsRet;
	}

	/**
	 * Gets the full name of a TypeRef.
	 *
	 * \param _ui32Row The row.
	 * \param _ui32Depth The recursion depth.
	 * \return Returns the name.
	 **/
	std::wstring CPeDotNet::TypeRefName( uint32_t _ui32Row, uint32_t _ui32Depth ) const {
		if ( !_ui32Row || _ui32Row > Rows( MX_T_TYPEREF ) || _ui32Depth > 16 ) { return std::wstring(); }
		const std::wstring wsName = String( Value( MX_T_TYPEREF, _ui32Row, 1 ) );
		const uint32_t ui32Scope = CodedToken( MX_CI_RESOLUTIONSCOPE, Value( MX_T_TYPEREF, _ui32Row, 0 ) );
		if ( (ui32Scope >> 24) == MX_T_TYPEREF && (ui32Scope & 0xFFFFFF) != _ui32Row ) { return TypeRefName( ui32Scope & 0xFFFFFF, _ui32Depth + 1 ) + std::wstring( 1, L'.' ) + wsName; }
		const std::wstring wsNs = String( Value( MX_T_TYPEREF, _ui32Row, 2 ) );
		return wsNs.size() ? wsNs + std::wstring( 1, L'.' ) + wsName : wsName;
	}

	/**
	 * Gets a description of any token.
	 *
	 * \param _ui32Token The token.
	 * \return Returns the description.
	 **/
	std::wstring CPeDotNet::TokenText( uint32_t _ui32Token ) const {
		const uint8_t ui8Table = uint8_t( _ui32Token >> 24 );
		const uint32_t ui32Row = _ui32Token & 0xFFFFFF;
		switch ( ui8Table ) {
			case MX_T_TYPEDEF : {}
			case MX_T_TYPEREF : {}
			case MX_T_TYPESPEC : {
				const std::wstring wsName = TypeName( _ui32Token );
				return wsName.size() ? wsName : Hex( _ui32Token, 8 );
			}
			case MX_T_METHODDEF : {}
			case MX_T_METHODSPEC : { return MethodTokenText( _ui32Token ); }
			case MX_T_FIELD : { return FieldTokenText( _ui32Token ); }
			case MX_T_MEMBERREF : {
				std::vector<uint8_t> vSig;
				if ( Blob( Value( MX_T_MEMBERREF, ui32Row, 2 ), vSig ) && vSig.size() && vSig[0] == 0x06 ) { return FieldTokenText( _ui32Token ); }
				return MethodTokenText( _ui32Token );
			}
			case 0x70 : {
				bool bValid = false;
				const std::wstring wsS = UserString( ui32Row, bValid );
				return bValid ? Literal( wsS ) : Hex( _ui32Token, 8 );
			}
			case MX_T_STANDALONESIG : { return SignatureText( Value( MX_T_STANDALONESIG, ui32Row, 0 ), MX_CONTEXT() ); }
			default : {
				if ( ui8Table < MX_T_KNOWN && ui32Row && ui32Row <= Rows( ui8Table ) ) {
					const std::wstring wsName = RowName( ui8Table, ui32Row );
					return TableName( ui8Table ) + _DEC_WS_2EBB67F1__ + Dec( ui32Row ) + _DEC_WS_C7D8C2C4__ + (wsName.size() ? std::wstring( 1, L' ' ) + wsName : std::wstring());
				}
				return Hex( _ui32Token, 8 );
			}
		}
	}

	/**
	 * Gets the name and signature blob of a method token.
	 *
	 * \param _ui32Token A MethodDef, MemberRef, or MethodSpec token.
	 * \return Returns a description like "void List<int>::Add(int)".
	 **/
	std::wstring CPeDotNet::MethodTokenText( uint32_t _ui32Token ) const {
		const uint32_t ui32Row = _ui32Token & 0xFFFFFF;
		const std::wstring wsSep = _DEC_WS_A27C1534___;
		switch ( _ui32Token >> 24 ) {
			case MX_T_METHODDEF : {
				if ( !ui32Row || ui32Row > Rows( MX_T_METHODDEF ) ) { return Hex( _ui32Token, 8 ); }
				std::vector<uint8_t> vSig;
				Blob( Value( MX_T_METHODDEF, ui32Row, 4 ), vSig );
				const uint32_t ui32Owner = MethodOwner( ui32Row );
				MX_CONTEXT cCtx;
				cCtx.ui32Type = ui32Owner;
				cCtx.ui32Method = ui32Row;
				const std::wstring wsName = (ui32Owner ? TypeDefName( ui32Owner, true ) + wsSep : std::wstring()) + String( Value( MX_T_METHODDEF, ui32Row, 3 ) );
				return MethodSigText( vSig, wsName, {}, cCtx );
			}
			case MX_T_MEMBERREF : {
				if ( !ui32Row || ui32Row > Rows( MX_T_MEMBERREF ) ) { return Hex( _ui32Token, 8 ); }
				std::vector<uint8_t> vSig;
				Blob( Value( MX_T_MEMBERREF, ui32Row, 2 ), vSig );
				return MethodSigText( vSig, RowName( MX_T_MEMBERREF, ui32Row ), {}, MX_CONTEXT() );
			}
			case MX_T_METHODSPEC : {
				if ( !ui32Row || ui32Row > Rows( MX_T_METHODSPEC ) ) { return Hex( _ui32Token, 8 ); }
				const uint32_t ui32Method = CodedToken( MX_CI_METHODDEFORREF, Value( MX_T_METHODSPEC, ui32Row, 0 ) );
				if ( (ui32Method >> 24) == MX_T_METHODSPEC ) { return Hex( _ui32Token, 8 ); }
				std::wstring wsBase = MethodTokenText( ui32Method );
				std::vector<uint8_t> vInst;
				std::wstring wsArgs;
				if ( Blob( Value( MX_T_METHODSPEC, ui32Row, 1 ), vInst ) && vInst.size() >= 2 && vInst[0] == 0x0A ) {
					size_t sPos = 1;
					uint32_t ui32Count = 0;
					std::vector<std::wstring> vArgs;
					if ( Compressed( vInst.data(), vInst.size(), sPos, ui32Count ) ) {
						for ( uint32_t I = 0; I < ui32Count && I < 64; ++I ) {
							const std::wstring wsT = SigType( vInst.data(), vInst.size(), sPos, MX_CONTEXT(), 1 );
							if ( wsT.empty() ) { break; }
							vArgs.push_back( wsT );
						}
					}
					wsArgs = std::wstring( 1, L'<' ) + Joined( vArgs, Comma() ) + std::wstring( 1, L'>' );
				}
				const size_t sParen = wsBase.find( L'(' );
				if ( sParen != std::wstring::npos && wsArgs.size() ) {
					size_t sInsert = sParen;
					if ( sInsert > 0 && wsBase[sInsert-1] == L'>' ) {
						const size_t sOpen = wsBase.rfind( L'<', sInsert - 1 );
						if ( sOpen != std::wstring::npos ) {
							wsBase.erase( sOpen, sInsert - sOpen );
							sInsert = sOpen;
						}
					}
					wsBase.insert( sInsert, wsArgs );
				}
				return wsBase;
			}
			default : { return Hex( _ui32Token, 8 ); }
		}
	}

	/**
	 * Gets a description of a field token.
	 *
	 * \param _ui32Token A Field or MemberRef token.
	 * \return Returns a description like "int Point::X".
	 **/
	std::wstring CPeDotNet::FieldTokenText( uint32_t _ui32Token ) const {
		const uint32_t ui32Row = _ui32Token & 0xFFFFFF;
		if ( (_ui32Token >> 24) == MX_T_FIELD ) {
			if ( !ui32Row || ui32Row > Rows( MX_T_FIELD ) ) { return Hex( _ui32Token, 8 ); }
			return FieldType( ui32Row ) + std::wstring( 1, L' ' ) + RowName( MX_T_FIELD, ui32Row );
		}
		if ( (_ui32Token >> 24) == MX_T_MEMBERREF ) {
			if ( !ui32Row || ui32Row > Rows( MX_T_MEMBERREF ) ) { return Hex( _ui32Token, 8 ); }
			std::vector<uint8_t> vSig;
			std::wstring wsType;
			if ( Blob( Value( MX_T_MEMBERREF, ui32Row, 2 ), vSig ) && vSig.size() > 1 ) {
				size_t sPos = 1;
				wsType = SigType( vSig.data(), vSig.size(), sPos, MX_CONTEXT(), 1 );
			}
			return wsType + std::wstring( 1, L' ' ) + RowName( MX_T_MEMBERREF, ui32Row );
		}
		return Hex( _ui32Token, 8 );
	}

	/**
	 * Gets the signature of a method as text.
	 *
	 * \param _ui32Row The MethodDef row.
	 * \param _bNames True to include parameter names.
	 * \return Returns the signature, for example "int Parse(string s)".
	 **/
	std::wstring CPeDotNet::MethodSignature( uint32_t _ui32Row, bool _bNames ) const {
		if ( !_ui32Row || _ui32Row > Rows( MX_T_METHODDEF ) ) { return std::wstring(); }
		std::vector<uint8_t> vSig;
		Blob( Value( MX_T_METHODDEF, _ui32Row, 4 ), vSig );
		std::vector<std::wstring> vNames;
		if ( _bNames ) {
			for ( uint32_t ui32P : Params( _ui32Row ) ) {
				const uint32_t ui32Seq = Value( MX_T_PARAM, ui32P, 1 );
				if ( !ui32Seq || ui32Seq > 256 ) { continue; }
				if ( vNames.size() < ui32Seq ) { vNames.resize( ui32Seq ); }
				vNames[ui32Seq-1] = String( Value( MX_T_PARAM, ui32P, 2 ) );
			}
		}
		MX_CONTEXT cCtx;
		cCtx.ui32Type = MethodOwner( _ui32Row );
		cCtx.ui32Method = _ui32Row;
		return MethodSigText( vSig, String( Value( MX_T_METHODDEF, _ui32Row, 3 ) ), vNames, cCtx );
	}

	/**
	 * Gets the type of a field as text.
	 *
	 * \param _ui32Row The Field row.
	 * \return Returns the type.
	 **/
	std::wstring CPeDotNet::FieldType( uint32_t _ui32Row ) const {
		std::vector<uint8_t> vSig;
		if ( !Blob( Value( MX_T_FIELD, _ui32Row, 2 ), vSig ) || vSig.size() < 2 || vSig[0] != 0x06 ) { return _DEC_WS_6464C2B0__; }
		MX_CONTEXT cCtx;
		cCtx.ui32Type = FieldOwner( _ui32Row );
		size_t sPos = 1;
		const std::wstring wsT = SigType( vSig.data(), vSig.size(), sPos, cCtx, 0 );
		return wsT.empty() ? std::wstring( _DEC_WS_6464C2B0__ ) : wsT;
	}

	/**
	 * Gets the type of a property as text.
	 *
	 * \param _ui32Row The Property row.
	 * \return Returns the type.
	 **/
	std::wstring CPeDotNet::PropertyType( uint32_t _ui32Row ) const {
		std::vector<uint8_t> vSig;
		if ( !Blob( Value( MX_T_PROPERTY, _ui32Row, 2 ), vSig ) || vSig.size() < 3 || (vSig[0] & 0x0F) != 0x08 ) { return _DEC_WS_6464C2B0__; }
		size_t sPos = 1;
		uint32_t ui32Count = 0;
		if ( !Compressed( vSig.data(), vSig.size(), sPos, ui32Count ) ) { return _DEC_WS_6464C2B0__; }
		const std::wstring wsType = SigType( vSig.data(), vSig.size(), sPos, MX_CONTEXT(), 0 );
		if ( !ui32Count ) { return wsType; }
		std::vector<std::wstring> vParams;
		for ( uint32_t I = 0; I < ui32Count && I < 64; ++I ) {
			const std::wstring wsP = SigType( vSig.data(), vSig.size(), sPos, MX_CONTEXT(), 0 );
			if ( wsP.empty() ) { break; }
			vParams.push_back( wsP );
		}
		return wsType + _DEC_WS_FB036F90__this_ + Joined( vParams, Comma() ) + std::wstring( 1, L']' );
	}

	/**
	 * Decodes a signature blob.
	 *
	 * \param _ui32Blob The blob index.
	 * \param _cContext The generic context.
	 * \return Returns the signature as text.
	 **/
	std::wstring CPeDotNet::SignatureText( uint32_t _ui32Blob, const MX_CONTEXT &_cContext ) const {
		std::vector<uint8_t> vSig;
		if ( !Blob( _ui32Blob, vSig ) || vSig.empty() ) { return std::wstring(); }
		const uint8_t ui8Kind = vSig[0] & 0x0F;
		size_t sPos = 1;
		if ( vSig[0] == 0x06 ) { return SigType( vSig.data(), vSig.size(), sPos, _cContext, 0 ); }
		if ( vSig[0] == 0x07 ) {
			uint32_t ui32Count = 0;
			if ( !Compressed( vSig.data(), vSig.size(), sPos, ui32Count ) ) { return std::wstring(); }
			std::vector<std::wstring> vLocals;
			for ( uint32_t I = 0; I < ui32Count && I < 4096; ++I ) {
				const std::wstring wsT = SigType( vSig.data(), vSig.size(), sPos, _cContext, 0 );
				if ( wsT.empty() ) { break; }
				vLocals.push_back( wsT );
			}
			return _DEC_WS_32DC6772_locals__ + Joined( vLocals, Comma() ) + std::wstring( 1, L')' );
		}
		if ( ui8Kind == 0x08 ) { return _DEC_WS_8BF21CDE_property; }
		if ( vSig[0] == 0x0A ) {
			uint32_t ui32Count = 0;
			std::vector<std::wstring> vArgs;
			if ( Compressed( vSig.data(), vSig.size(), sPos, ui32Count ) ) {
				for ( uint32_t I = 0; I < ui32Count && I < 64; ++I ) {
					const std::wstring wsT = SigType( vSig.data(), vSig.size(), sPos, _cContext, 0 );
					if ( wsT.empty() ) { break; }
					vArgs.push_back( wsT );
				}
			}
			return std::wstring( 1, L'<' ) + Joined( vArgs, Comma() ) + std::wstring( 1, L'>' );
		}
		if ( ui8Kind <= 0x05 || ui8Kind == 0x09 ) { return MethodSigText( vSig, _DEC_WS_5E593A60_method, {}, _cContext ); }
		sPos = 0;
		return SigType( vSig.data(), vSig.size(), sPos, _cContext, 0 );
	}

	/**
	 * Decodes a type in a signature.
	 *
	 * \param _pui8Sig The signature.
	 * \param _sSize The size.
	 * \param _sPos The position (updated).
	 * \param _cContext The generic context.
	 * \param _ui32Depth The recursion depth.
	 * \return Returns the type, or an empty string on failure.
	 **/
	std::wstring CPeDotNet::SigType( const uint8_t * _pui8Sig, size_t _sSize, size_t &_sPos, const MX_CONTEXT &_cContext, uint32_t _ui32Depth ) const {
		if ( _ui32Depth > MAX_DEPTH || _sPos >= _sSize ) { return std::wstring(); }
		const uint8_t ui8E = _pui8Sig[_sPos++];
		auto fTypeToken = [&]( uint32_t &_ui32Token ) -> bool {
			uint32_t ui32V = 0;
			if ( !Compressed( _pui8Sig, _sSize, _sPos, ui32V ) ) { return false; }
			static const uint8_t s_ui8Tables[4] = { MX_T_TYPEDEF, MX_T_TYPEREF, MX_T_TYPESPEC, NA };
			const uint8_t ui8T = s_ui8Tables[ui32V & 3];
			if ( ui8T == NA ) { return false; }
			_ui32Token = (uint32_t( ui8T ) << 24) | (ui32V >> 2);
			return true;
		};
		auto fNamed = [&]( uint32_t _ui32Token ) {
			if ( (_ui32Token >> 24) == MX_T_TYPESPEC && _ui32Depth > 8 ) { return std::wstring( _DEC_WS_D636254D_TypeSpec ); }
			std::wstring wsN = TypeName( _ui32Token );
			if ( wsN.empty() ) { wsN = Hex( _ui32Token, 8 ); }
			return wsN;
		};
		switch ( ui8E ) {
			case 0x01 : { return _DEC_WS_D27BD9EE_void; }
			case 0x02 : { return _DEC_WS_55813692_bool; }
			case 0x03 : { return _DEC_WS_8CFE579F_char; }
			case 0x04 : { return _DEC_WS_C4D42870_sbyte; }
			case 0x05 : { return _DEC_WS_9DC09A6E_byte; }
			case 0x06 : { return _DEC_WS_8F2890A2_short; }
			case 0x07 : { return _DEC_WS_A3275A6E_ushort; }
			case 0x08 : { return _DEC_WS_1451DAB1_int; }
			case 0x09 : { return _DEC_WS_96B58C11_uint; }
			case 0x0A : { return _DEC_WS_3B97A968_long; }
			case 0x0B : { return _DEC_WS_EDC3EED6_ulong; }
			case 0x0C : { return _DEC_WS_C9A55E95_float; }
			case 0x0D : { return _DEC_WS_DAE7F2EF_double; }
			case 0x0E : { return _DEC_WS_9EBEB2A9_string; }
			case 0x16 : { return _DEC_WS_C5E38BB7_TypedReference; }
			case 0x18 : { return _DEC_WS_11AD5C8F_nint; }
			case 0x19 : { return _DEC_WS_57D16D3C_nuint; }
			case 0x1C : { return _DEC_WS_A8ADABEC_object; }
			case 0x0F : {
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				return wsT.empty() ? wsT : wsT + std::wstring( 1, L'*' );
			}
			case 0x10 : {
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				return wsT.empty() ? wsT : _DEC_WS_A6A75229_ref_ + wsT;
			}
			case 0x45 : {
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				return wsT.empty() ? wsT : wsT + _DEC_WS_0634A2A6__pinned;
			}
			case 0x41 : { return _DEC_WS_1A43B61B____; }
			case 0x11 : {}
			case 0x12 : {
				uint32_t ui32Token = 0;
				if ( !fTypeToken( ui32Token ) ) { return std::wstring(); }
				return fNamed( ui32Token );
			}
			case 0x13 : {}
			case 0x1E : {
				uint32_t ui32N = 0;
				if ( !Compressed( _pui8Sig, _sSize, _sPos, ui32N ) ) { return std::wstring(); }
				const bool bMethod = ui8E == 0x1E;
				const uint32_t ui32Owner = bMethod ? _cContext.ui32Method : _cContext.ui32Type;
				if ( ui32Owner ) {
					const std::vector<std::wstring> vNames = GenericParams( bMethod ? MX_T_METHODDEF : MX_T_TYPEDEF, ui32Owner );
					if ( ui32N < vNames.size() && vNames[ui32N].size() ) { return vNames[ui32N]; }
				}
				return (bMethod ? _DEC_WS_812F1742___ : _DEC_WS_9E6BFFD3__) + Dec( ui32N );
			}
			case 0x1D : {
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				return wsT.empty() ? wsT : wsT + _DEC_WS_0D4CBB29___;
			}
			case 0x14 : {
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				uint32_t ui32Rank = 0, ui32Sizes = 0, ui32Bounds = 0;
				if ( wsT.empty() || !Compressed( _pui8Sig, _sSize, _sPos, ui32Rank ) || !Compressed( _pui8Sig, _sSize, _sPos, ui32Sizes ) ) { return std::wstring(); }
				for ( uint32_t I = 0; I < ui32Sizes; ++I ) {
					uint32_t ui32S = 0;
					if ( !Compressed( _pui8Sig, _sSize, _sPos, ui32S ) ) { return std::wstring(); }
				}
				if ( !Compressed( _pui8Sig, _sSize, _sPos, ui32Bounds ) ) { return std::wstring(); }
				for ( uint32_t I = 0; I < ui32Bounds; ++I ) {
					int32_t i32B = 0;
					if ( !CompressedSigned( _pui8Sig, _sSize, _sPos, i32B ) ) { return std::wstring(); }
				}
				return wsT + std::wstring( 1, L'[' ) + std::wstring( std::min<uint32_t>( ui32Rank ? ui32Rank - 1 : 0, 32 ), L',' ) + std::wstring( 1, L']' );
			}
			case 0x15 : {
				if ( _sPos >= _sSize ) { return std::wstring(); }
				++_sPos;
				uint32_t ui32Token = 0, ui32Count = 0;
				if ( !fTypeToken( ui32Token ) || !Compressed( _pui8Sig, _sSize, _sPos, ui32Count ) ) { return std::wstring(); }
				std::wstring wsBase = fNamed( ui32Token );
				if ( (ui32Token >> 24) == MX_T_TYPEDEF ) {
					const size_t sLt = wsBase.rfind( L'<' );
					if ( sLt != std::wstring::npos && wsBase.back() == L'>' ) { wsBase.erase( sLt ); }
				}
				else { wsBase = StripArity( wsBase ); }
				std::vector<std::wstring> vArgs;
				for ( uint32_t I = 0; I < ui32Count; ++I ) {
					if ( I >= 64 ) { return std::wstring(); }
					const std::wstring wsA = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
					if ( wsA.empty() ) { return std::wstring(); }
					vArgs.push_back( wsA );
				}
				return wsBase + std::wstring( 1, L'<' ) + Joined( vArgs, Comma() ) + std::wstring( 1, L'>' );
			}
			case 0x1B : {
				if ( _sPos >= _sSize ) { return std::wstring(); }
				const uint8_t ui8Conv = _pui8Sig[_sPos++];
				uint32_t ui32Gen = 0, ui32Count = 0;
				if ( (ui8Conv & 0x10) && !Compressed( _pui8Sig, _sSize, _sPos, ui32Gen ) ) { return std::wstring(); }
				if ( !Compressed( _pui8Sig, _sSize, _sPos, ui32Count ) ) { return std::wstring(); }
				const std::wstring wsRet = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				if ( wsRet.empty() ) { return wsRet; }
				std::vector<std::wstring> vParts;
				for ( uint32_t I = 0; I < ui32Count; ++I ) {
					if ( I >= 64 ) { return std::wstring(); }
					const std::wstring wsP = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
					if ( wsP.empty() ) { return std::wstring(); }
					vParts.push_back( wsP );
				}
				vParts.push_back( wsRet );
				const uint8_t ui8Cc = ui8Conv & 0x0F;
				std::wstring wsConv;
				if ( ui8Cc >= 1 && ui8Cc <= 4 ) {
					const std::wstring wsNames[4] = { _DEC_WS_29FDA90C_Cdecl, _DEC_WS_9E9A422C_Stdcall, _DEC_WS_70541478_Thiscall, _DEC_WS_CB3F9A10_Fastcall };
					wsConv = _DEC_WS_8C9C0893__unmanaged_ + wsNames[ui8Cc-1] + std::wstring( 1, L']' );
				}
				return _DEC_WS_53E37F22_delegate_ + wsConv + std::wstring( 1, L'<' ) + Joined( vParts, Comma() ) + std::wstring( 1, L'>' );
			}
			case 0x1F : {}
			case 0x20 : {
				uint32_t ui32Token = 0;
				if ( !fTypeToken( ui32Token ) ) { return std::wstring(); }
				const std::wstring wsT = SigType( _pui8Sig, _sSize, _sPos, _cContext, _ui32Depth + 1 );
				if ( wsT.empty() ) { return wsT; }
				return wsT + (ui8E == 0x1F ? _DEC_WS_6F9E7D89__modreq_ : _DEC_WS_AA776715__modopt_) + fNamed( ui32Token ) + std::wstring( 1, L')' );
			}
			default : { return std::wstring(); }
		}
	}

	/**
	 * Decodes a method signature.
	 *
	 * \param _vSig The signature.
	 * \param _wsName The method name.
	 * \param _vNames The parameter names (may be empty).
	 * \param _cContext The generic context.
	 * \return Returns the signature as text.
	 **/
	std::wstring CPeDotNet::MethodSigText( const std::vector<uint8_t> &_vSig, const std::wstring &_wsName, const std::vector<std::wstring> &_vNames, const MX_CONTEXT &_cContext ) const {
		if ( _vSig.empty() ) { return _wsName + _DEC_WS_D3737C1A____; }
		const uint8_t ui8Conv = _vSig[0];
		size_t sPos = 1;
		uint32_t ui32Gen = 0, ui32Count = 0;
		if ( (ui8Conv & 0x10) && !Compressed( _vSig.data(), _vSig.size(), sPos, ui32Gen ) ) { return _wsName + _DEC_WS_D3737C1A____; }
		if ( !Compressed( _vSig.data(), _vSig.size(), sPos, ui32Count ) ) { return _wsName + _DEC_WS_D3737C1A____; }
		const std::wstring wsRet = SigType( _vSig.data(), _vSig.size(), sPos, _cContext, 0 );
		std::vector<std::wstring> vParams;
		size_t sNamed = 0;
		for ( uint32_t I = 0; I < ui32Count && I < 1024; ++I ) {
			std::wstring wsP = SigType( _vSig.data(), _vSig.size(), sPos, _cContext, 0 );
			if ( wsP.empty() ) {
				vParams.push_back( _DEC_WS_6464C2B0__ );
				break;
			}
			if ( wsP == _DEC_WS_1A43B61B____ ) {
				vParams.push_back( wsP );
				--I;
				continue;
			}
			if ( sNamed < _vNames.size() && _vNames[sNamed].size() ) { wsP += std::wstring( 1, L' ' ) + _vNames[sNamed]; }
			++sNamed;
			vParams.push_back( wsP );
		}
		std::wstring wsGen;
		if ( ui32Gen ) {
			std::vector<std::wstring> vG;
			if ( _cContext.ui32Method ) { vG = GenericParams( MX_T_METHODDEF, _cContext.ui32Method ); }
			for ( uint32_t I = uint32_t( vG.size() ); I < ui32Gen && I < 64; ++I ) { vG.push_back( _DEC_WS_812F1742___ + Dec( I ) ); }
			wsGen = std::wstring( 1, L'<' ) + Joined( vG, Comma() ) + std::wstring( 1, L'>' );
		}
		std::wstring wsPrefix;
		if ( (ui8Conv & 0x0F) == 0x05 ) { wsPrefix = _DEC_WS_9753A4CF_vararg_; }
		return wsPrefix + (wsRet.empty() ? std::wstring( _DEC_WS_6464C2B0__ ) : wsRet) + std::wstring( 1, L' ' ) + _wsName + wsGen + std::wstring( 1, L'(' ) + Joined( vParams, Comma() ) + std::wstring( 1, L')' );
	}

	/**
	 * Gets the members of a type.
	 *
	 * \param _ui8Table MX_T_FIELD, MX_T_METHODDEF, MX_T_PROPERTY, or MX_T_EVENT.
	 * \param _ui32Type The TypeDef row.
	 * \return Returns the rows.
	 **/
	std::vector<uint32_t> CPeDotNet::Members( uint8_t _ui8Table, uint32_t _ui32Type ) const {
		switch ( _ui8Table ) {
			case MX_T_FIELD : { return ListRange( MX_T_TYPEDEF, _ui32Type, 4, MX_T_FIELD ); }
			case MX_T_METHODDEF : { return ListRange( MX_T_TYPEDEF, _ui32Type, 5, MX_T_METHODDEF ); }
			case MX_T_PROPERTY : {}
			case MX_T_EVENT : {
				const uint8_t ui8Map = _ui8Table == MX_T_PROPERTY ? MX_T_PROPERTYMAP : MX_T_EVENTMAP;
				for ( uint32_t I = 1; I <= Rows( ui8Map ); ++I ) {
					if ( Value( ui8Map, I, 0 ) == _ui32Type ) { return ListRange( ui8Map, I, 1, _ui8Table ); }
				}
				return {};
			}
			default : { return {}; }
		}
	}

	/**
	 * Gets the parameter rows of a method.
	 *
	 * \param _ui32Method The MethodDef row.
	 * \return Returns the Param rows.
	 **/
	std::vector<uint32_t> CPeDotNet::Params( uint32_t _ui32Method ) const { return ListRange( MX_T_METHODDEF, _ui32Method, 5, MX_T_PARAM ); }

	/**
	 * Gets the range of a list column (FieldList, MethodList, ParamList, EventList, PropertyList).
	 *
	 * \param _ui8Owner The owning table.
	 * \param _ui32Row The owning row.
	 * \param _sColumn The list column.
	 * \param _ui8Target The target table.
	 * \return Returns the target rows (resolved through pointer tables).
	 **/
	std::vector<uint32_t> CPeDotNet::ListRange( uint8_t _ui8Owner, uint32_t _ui32Row, size_t _sColumn, uint8_t _ui8Target ) const {
		std::vector<uint32_t> vRet;
		if ( !_ui32Row || _ui32Row > Rows( _ui8Owner ) ) { return vRet; }
		const uint8_t ui8Ptr = PtrTable( _ui8Target );
		const bool bPtr = ui8Ptr != NA && Rows( ui8Ptr ) != 0;
		const uint32_t ui32Count = bPtr ? Rows( ui8Ptr ) : Rows( _ui8Target );
		const uint32_t ui32Start = Value( _ui8Owner, _ui32Row, _sColumn );
		const uint32_t ui32End = _ui32Row < Rows( _ui8Owner ) ? Value( _ui8Owner, _ui32Row + 1, _sColumn ) : ui32Count + 1;
		const uint32_t ui32Lo = std::max<uint32_t>( ui32Start, 1 );
		const uint32_t ui32Hi = std::min<uint32_t>( ui32End, ui32Count + 1 );
		if ( ui32Hi <= ui32Lo ) { return vRet; }
		vRet.reserve( ui32Hi - ui32Lo );
		for ( uint32_t I = ui32Lo; I < ui32Hi; ++I ) {
			const uint32_t ui32R = bPtr ? Value( ui8Ptr, I, 0 ) : I;
			if ( ui32R && ui32R <= Rows( _ui8Target ) ) { vRet.push_back( ui32R ); }
		}
		return vRet;
	}

	/**
	 * Gets the generic parameter names of a type or method.
	 *
	 * \param _ui8Table MX_T_TYPEDEF or MX_T_METHODDEF.
	 * \param _ui32Row The row.
	 * \return Returns the names in order.
	 **/
	std::vector<std::wstring> CPeDotNet::GenericParams( uint8_t _ui8Table, uint32_t _ui32Row ) const {
		std::vector<std::wstring> vRet;
		const uint32_t ui32Token = (uint32_t( _ui8Table ) << 24) | _ui32Row;
		auto aIt = std::lower_bound( m_vGenerics.begin(), m_vGenerics.end(), std::make_pair( ui32Token, uint32_t( 0 ) ) );
		for ( ; aIt != m_vGenerics.end() && aIt->first == ui32Token && vRet.size() < 64; ++aIt ) {
			const uint32_t ui32Num = Value( MX_T_GENERICPARAM, aIt->second, 0 );
			if ( ui32Num >= 64 ) { continue; }
			if ( vRet.size() <= ui32Num ) { vRet.resize( ui32Num + 1 ); }
			vRet[ui32Num] = String( Value( MX_T_GENERICPARAM, aIt->second, 3 ) );
		}
		for ( size_t I = 0; I < vRet.size(); ++I ) {
			if ( vRet[I].empty() ) { vRet[I] = (_ui8Table == MX_T_METHODDEF ? _DEC_WS_812F1742___ : _DEC_WS_9E6BFFD3__) + Dec( I ); }
		}
		return vRet;
	}

	/**
	 * Describes the kind of a type (class, interface, struct, enum, delegate).
	 *
	 * \param _ui32Type The TypeDef row.
	 * \return Returns the kind.
	 **/
	std::wstring CPeDotNet::TypeKind( uint32_t _ui32Type ) const {
		const uint32_t ui32Flags = Value( MX_T_TYPEDEF, _ui32Type, 0 );
		if ( ui32Flags & 0x20 ) { return _DEC_WS_34F4ECDD_interface; }
		const std::wstring wsBase = TypeName( CodedToken( MX_CI_TYPEDEFORREF, Value( MX_T_TYPEDEF, _ui32Type, 3 ) ) );
		const std::wstring wsSelf = TypeDefName( _ui32Type, true );
		if ( wsBase == _DEC_WS_FD6EF431_System_Enum ) { return _DEC_WS_0EBEAE51_enum; }
		if ( wsBase == _DEC_WS_BDE874C4_System_ValueType && wsSelf != _DEC_WS_FD6EF431_System_Enum ) { return _DEC_WS_BA92D72E_struct; }
		if ( wsBase == _DEC_WS_E10B58D0_System_MulticastDelegate && wsSelf != _DEC_WS_A0075822_System_Delegate ) { return _DEC_WS_5F8662FE_delegate; }
		if ( (ui32Flags & 0x180) == 0x180 ) { return _DEC_WS_ACAF4FD1_static_class; }
		return _DEC_WS_ED4B199F_class;
	}

	/**
	 * Describes type flags.
	 *
	 * \param _ui32Flags The flags.
	 * \return Returns the attributes (for example "public sealed abstract").
	 **/
	std::wstring CPeDotNet::TypeAttributes( uint32_t _ui32Flags ) {
		std::vector<std::wstring> vParts;
		switch ( _ui32Flags & 7 ) {
			case 0 : { vParts.push_back( _DEC_WS_0BF31D03_internal ); break; }
			case 1 : { vParts.push_back( _DEC_WS_3BB42E1D_public ); break; }
			case 2 : { vParts.push_back( _DEC_WS_D46C46EC_nested_public ); break; }
			case 3 : { vParts.push_back( _DEC_WS_1853DB33_nested_private ); break; }
			case 4 : { vParts.push_back( _DEC_WS_FD54CAF3_nested_protected ); break; }
			case 5 : { vParts.push_back( _DEC_WS_453DCB4D_nested_internal ); break; }
			case 6 : { vParts.push_back( _DEC_WS_BCAED7E9_nested_private_protected ); break; }
			default : { vParts.push_back( _DEC_WS_30A237A4_nested_protected_internal ); break; }
		}
		if ( (_ui32Flags & 0x18) == 0x08 ) { vParts.push_back( _DEC_WS_D3281BB0_sequential ); }
		else if ( (_ui32Flags & 0x18) == 0x10 ) { vParts.push_back( _DEC_WS_9AA6D04C_explicit ); }
		if ( _ui32Flags & 0x20 ) { vParts.push_back( _DEC_WS_34F4ECDD_interface ); }
		if ( _ui32Flags & 0x80 ) { vParts.push_back( _DEC_WS_75355FA1_abstract ); }
		if ( _ui32Flags & 0x100 ) { vParts.push_back( _DEC_WS_FDA4BE70_sealed ); }
		if ( _ui32Flags & 0x400 ) { vParts.push_back( _DEC_WS_4CBD8DAA_specialname ); }
		if ( _ui32Flags & 0x800 ) { vParts.push_back( _DEC_WS_D5AA0980_rtspecialname ); }
		if ( _ui32Flags & 0x1000 ) { vParts.push_back( _DEC_WS_9D4ECE1D_import ); }
		if ( _ui32Flags & 0x2000 ) { vParts.push_back( _DEC_WS_FB69D357_serializable ); }
		if ( _ui32Flags & 0x4000 ) { vParts.push_back( _DEC_WS_282A5ECF_windowsruntime ); }
		if ( (_ui32Flags & 0x30000) == 0x10000 ) { vParts.push_back( _DEC_WS_D3B1B460_unicode ); }
		else if ( (_ui32Flags & 0x30000) == 0x20000 ) { vParts.push_back( _DEC_WS_E158A708_autochar ); }
		if ( _ui32Flags & 0x40000 ) { vParts.push_back( _DEC_WS_D6225C67_hassecurity ); }
		if ( _ui32Flags & 0x100000 ) { vParts.push_back( _DEC_WS_9DA2C115_beforefieldinit ); }
		if ( _ui32Flags & 0x200000 ) { vParts.push_back( _DEC_WS_21507808_forwarder ); }
		return Joined( vParts, std::wstring( 1, L' ' ) );
	}

	/**
	 * Describes method flags.
	 *
	 * \param _ui16Flags The flags.
	 * \param _ui16ImplFlags The implementation flags.
	 * \return Returns the attributes.
	 **/
	std::wstring CPeDotNet::MethodAttributes( uint16_t _ui16Flags, uint16_t _ui16ImplFlags ) {
		std::vector<std::wstring> vParts = { Access( _ui16Flags ) };
		if ( _ui16Flags & 0x10 ) { vParts.push_back( _DEC_WS_80C02825_static ); }
		if ( _ui16Flags & 0x20 ) { vParts.push_back( _DEC_WS_ECD55CC6_final ); }
		if ( _ui16Flags & 0x40 ) { vParts.push_back( _DEC_WS_30B83DB7_virtual ); }
		if ( _ui16Flags & 0x80 ) { vParts.push_back( _DEC_WS_2D4D43BA_hidebysig ); }
		if ( _ui16Flags & 0x100 ) { vParts.push_back( _DEC_WS_D864B58B_newslot ); }
		if ( _ui16Flags & 0x200 ) { vParts.push_back( _DEC_WS_AFAE8D3A_strict ); }
		if ( _ui16Flags & 0x400 ) { vParts.push_back( _DEC_WS_75355FA1_abstract ); }
		if ( _ui16Flags & 0x800 ) { vParts.push_back( _DEC_WS_4CBD8DAA_specialname ); }
		if ( _ui16Flags & 0x1000 ) { vParts.push_back( _DEC_WS_D5AA0980_rtspecialname ); }
		if ( _ui16Flags & 0x2000 ) { vParts.push_back( _DEC_WS_65CC8153_pinvokeimpl ); }
		if ( _ui16Flags & 0x0008 ) { vParts.push_back( _DEC_WS_4BA74EC8_unmanagedexp ); }
		if ( _ui16Flags & 0x4000 ) { vParts.push_back( _DEC_WS_D6225C67_hassecurity ); }
		if ( _ui16Flags & 0x8000 ) { vParts.push_back( _DEC_WS_A698587C_reqsecobj ); }
		switch ( _ui16ImplFlags & 3 ) {
			case 0 : { vParts.push_back( _DEC_WS_45EB51F6_cil ); break; }
			case 1 : { vParts.push_back( _DEC_WS_C0881DB7_native ); break; }
			case 2 : { vParts.push_back( _DEC_WS_15BC8A0C_optil ); break; }
			default : { vParts.push_back( _DEC_WS_D5A60C7B_runtime ); break; }
		}
		vParts.push_back( (_ui16ImplFlags & 0x4) ? _DEC_WS_0AC06F2B_unmanaged : _DEC_WS_0EF090E8_managed );
		if ( _ui16ImplFlags & 0x8 ) { vParts.push_back( _DEC_WS_E41086B8_noinlining ); }
		if ( _ui16ImplFlags & 0x10 ) { vParts.push_back( _DEC_WS_64C3C2C9_forwardref ); }
		if ( _ui16ImplFlags & 0x20 ) { vParts.push_back( _DEC_WS_EDEA11BC_synchronized ); }
		if ( _ui16ImplFlags & 0x40 ) { vParts.push_back( _DEC_WS_A4E72FC7_nooptimization ); }
		if ( _ui16ImplFlags & 0x80 ) { vParts.push_back( _DEC_WS_8762CBE8_preservesig ); }
		if ( _ui16ImplFlags & 0x100 ) { vParts.push_back( _DEC_WS_87572B8D_aggressiveinlining ); }
		if ( _ui16ImplFlags & 0x200 ) { vParts.push_back( _DEC_WS_D9310047_aggressiveoptimization ); }
		if ( _ui16ImplFlags & 0x1000 ) { vParts.push_back( _DEC_WS_6286DB05_internalcall ); }
		return Joined( vParts, std::wstring( 1, L' ' ) );
	}

	/**
	 * Describes field flags.
	 *
	 * \param _ui16Flags The flags.
	 * \return Returns the attributes.
	 **/
	std::wstring CPeDotNet::FieldAttributes( uint16_t _ui16Flags ) {
		std::vector<std::wstring> vParts = { Access( _ui16Flags ) };
		if ( _ui16Flags & 0x10 ) { vParts.push_back( _DEC_WS_80C02825_static ); }
		if ( _ui16Flags & 0x20 ) { vParts.push_back( _DEC_WS_3C5ECBF8_readonly ); }
		if ( _ui16Flags & 0x40 ) { vParts.push_back( _DEC_WS_6AC664EF_const ); }
		if ( _ui16Flags & 0x80 ) { vParts.push_back( _DEC_WS_C6FA0ED0_notserialized ); }
		if ( _ui16Flags & 0x100 ) { vParts.push_back( _DEC_WS_DA2BA1B4_hasfieldrva ); }
		if ( _ui16Flags & 0x200 ) { vParts.push_back( _DEC_WS_4CBD8DAA_specialname ); }
		if ( _ui16Flags & 0x400 ) { vParts.push_back( _DEC_WS_D5AA0980_rtspecialname ); }
		if ( _ui16Flags & 0x1000 ) { vParts.push_back( _DEC_WS_301B7F74_marshal ); }
		if ( _ui16Flags & 0x2000 ) { vParts.push_back( _DEC_WS_65CC8153_pinvokeimpl ); }
		if ( _ui16Flags & 0x8000 ) { vParts.push_back( _DEC_WS_364FF0C7_hasdefault ); }
		return Joined( vParts, std::wstring( 1, L' ' ) );
	}

	/**
	 * Describes CLI header flags.
	 *
	 * \param _ui32Flags The flags.
	 * \return Returns the names.
	 **/
	std::wstring CPeDotNet::HeaderFlags( uint32_t _ui32Flags ) {
		std::vector<std::wstring> vParts;
		if ( _ui32Flags & MX_CF_ILONLY ) { vParts.push_back( _DEC_WS_3439E68B_IL_only ); }
		if ( _ui32Flags & MX_CF_32BITREQUIRED ) { vParts.push_back( _DEC_WS_A3F9E4D6_32_bit_required ); }
		if ( _ui32Flags & MX_CF_32BITPREFERRED ) { vParts.push_back( _DEC_WS_7C177520_32_bit_preferred ); }
		if ( _ui32Flags & MX_CF_IL_LIBRARY ) { vParts.push_back( _DEC_WS_7C19919B_IL_library ); }
		if ( _ui32Flags & MX_CF_STRONGNAMESIGNED ) { vParts.push_back( _DEC_WS_C605F9C6_strong_name_signed ); }
		if ( _ui32Flags & MX_CF_NATIVE_ENTRYPOINT ) { vParts.push_back( _DEC_WS_E9A9F0F7_native_entry_point ); }
		if ( _ui32Flags & MX_CF_TRACKDEBUGDATA ) { vParts.push_back( _DEC_WS_8E6044DA_track_debug_data ); }
		if ( vParts.empty() ) { vParts.push_back( _DEC_WS_7F9000CF_none ); }
		return Joined( vParts, Comma() );
	}

	/**
	 * Gets the decoded custom attributes of a token.
	 *
	 * \param _ui32Token The parent token (0 for all attributes).
	 * \return Returns the attributes.
	 **/
	std::vector<CPeDotNet::MX_ATTRIBUTE> CPeDotNet::Attributes( uint32_t _ui32Token ) const {
		std::vector<MX_ATTRIBUTE> vRet;
		for ( uint32_t I = 1; I <= Rows( MX_T_CUSTOMATTRIBUTE ); ++I ) {
			const uint32_t ui32Parent = CodedToken( MX_CI_HASCUSTOMATTRIBUTE, Value( MX_T_CUSTOMATTRIBUTE, I, 0 ) );
			if ( _ui32Token && ui32Parent != _ui32Token ) { continue; }
			MX_ATTRIBUTE aAttr;
			aAttr.ui32Row = I;
			aAttr.ui32Parent = ui32Parent;
			aAttr.wsType = RowName( MX_T_CUSTOMATTRIBUTE, I );
			const uint32_t ui32Ctor = CodedToken( MX_CI_CUSTOMATTRIBUTETYPE, Value( MX_T_CUSTOMATTRIBUTE, I, 1 ) );
			std::vector<uint8_t> vValue;
			if ( Blob( Value( MX_T_CUSTOMATTRIBUTE, I, 2 ), vValue ) ) {
				try {
					aAttr.bDecoded = DecodeAttribute( ui32Ctor, vValue, aAttr.wsArguments );
				}
				catch ( ... ) { aAttr.bDecoded = false; }
				if ( !aAttr.bDecoded ) {
					aAttr.wsArguments.clear();
					for ( size_t J = 0; J < vValue.size() && J < 32; ++J ) {
						if ( J ) { aAttr.wsArguments.push_back( L' ' ); }
						aAttr.wsArguments += Hex( vValue[J], 2 ).substr( 2 );
					}
					if ( vValue.size() > 32 ) { aAttr.wsArguments += _DEC_WS_2F26EA7A_____; }
				}
			}
			vRet.push_back( aAttr );
		}
		return vRet;
	}

	/**
	 * Gets the parameter types of a method signature.
	 *
	 * \param _vSig The signature.
	 * \param _vTypes Receives, per parameter, { element type, array element type, enum size }.
	 * \param _vNames Receives the type names.
	 * \return Returns true if the signature was decoded.
	 **/
	bool CPeDotNet::MethodParams( const std::vector<uint8_t> &_vSig, std::vector<std::vector<uint8_t>> &_vTypes, std::vector<std::wstring> &_vNames ) const {
		_vTypes.clear();
		_vNames.clear();
		if ( _vSig.empty() ) { return false; }
		size_t sPos = 1;
		uint32_t ui32Gen = 0, ui32Count = 0;
		if ( (_vSig[0] & 0x10) && !Compressed( _vSig.data(), _vSig.size(), sPos, ui32Gen ) ) { return false; }
		if ( !Compressed( _vSig.data(), _vSig.size(), sPos, ui32Count ) || ui32Count > 64 ) { return false; }
		if ( SigType( _vSig.data(), _vSig.size(), sPos, MX_CONTEXT(), 0 ).empty() ) { return false; }
		for ( uint32_t I = 0; I < ui32Count; ++I ) {
			const size_t sStart = sPos;
			const std::wstring wsT = SigType( _vSig.data(), _vSig.size(), sPos, MX_CONTEXT(), 0 );
			if ( wsT.empty() ) { return false; }
			uint8_t ui8E = _vSig[sStart], ui8Sub = 0, ui8Enum = 0;
			if ( ui8E == 0x1D && sStart + 1 < _vSig.size() ) {
				ui8Sub = _vSig[sStart+1];
				if ( ui8Sub == 0x12 && wsT == _DEC_WS_52464CD6_System_Type__ ) { ui8Sub = 0x50; }
				else if ( ui8Sub == 0x11 ) { ui8Sub = 0x55; }
			}
			if ( ui8E == 0x12 ) { ui8E = wsT == _DEC_WS_7F0E0D49_System_Type ? 0x50 : 0x12; }
			else if ( ui8E == 0x11 ) {
				ui8E = 0x55;
				size_t sTok = sStart + 1;
				uint32_t ui32V = 0;
				if ( Compressed( _vSig.data(), _vSig.size(), sTok, ui32V ) && (ui32V & 3) == 0 ) {
					for ( uint32_t ui32F : Members( MX_T_FIELD, ui32V >> 2 ) ) {
						if ( !(Value( MX_T_FIELD, ui32F, 0 ) & 0x10) ) {
							std::vector<uint8_t> vF;
							if ( Blob( Value( MX_T_FIELD, ui32F, 2 ), vF ) && vF.size() >= 2 ) {
								switch ( vF[1] ) {
									case 0x02 : {}
									case 0x04 : {}
									case 0x05 : { ui8Enum = 1; break; }
									case 0x03 : {}
									case 0x06 : {}
									case 0x07 : { ui8Enum = 2; break; }
									case 0x0A : {}
									case 0x0B : { ui8Enum = 8; break; }
									default : { ui8Enum = 4; }
								}
							}
							break;
						}
					}
				}
			}
			_vTypes.push_back( { ui8E, ui8Sub, ui8Enum } );
			_vNames.push_back( wsT );
		}
		return true;
	}

	/**
	 * Decodes a custom attribute value.
	 *
	 * \param _ui32Ctor The constructor token.
	 * \param _vValue The value blob.
	 * \param _wsText Receives the arguments.
	 * \return Returns true if the value was decoded.
	 **/
	bool CPeDotNet::DecodeAttribute( uint32_t _ui32Ctor, const std::vector<uint8_t> &_vValue, std::wstring &_wsText ) const {
		_wsText.clear();
		if ( _vValue.size() < 2 || Le16( _vValue.data() ) != 0x0001 ) { return false; }
		std::vector<uint8_t> vSig;
		if ( (_ui32Ctor >> 24) == MX_T_METHODDEF ) { Blob( Value( MX_T_METHODDEF, _ui32Ctor & 0xFFFFFF, 4 ), vSig ); }
		else if ( (_ui32Ctor >> 24) == MX_T_MEMBERREF ) { Blob( Value( MX_T_MEMBERREF, _ui32Ctor & 0xFFFFFF, 2 ), vSig ); }
		else { return false; }
		std::vector<std::vector<uint8_t>> vTypes;
		std::vector<std::wstring> vNames;
		if ( !MethodParams( vSig, vTypes, vNames ) ) { return false; }
		const uint8_t * pui8D = _vValue.data();
		const size_t sSize = _vValue.size();
		size_t sPos = 2;
		uint8_t ui8Guess = 4;
		auto fSerString = [&]( std::wstring &_wsOut, bool &_bNull ) -> bool {
			_bNull = false;
			if ( sPos >= sSize ) { return false; }
			if ( pui8D[sPos] == 0xFF ) {
				++sPos;
				_bNull = true;
				return true;
			}
			uint32_t ui32Len = 0;
			if ( !Compressed( pui8D, sSize, sPos, ui32Len ) || sPos + ui32Len > sSize ) { return false; }
			_wsOut = Utf8ToWide( pui8D + sPos, ui32Len );
			sPos += ui32Len;
			return true;
		};
		std::function<bool ( uint8_t, uint8_t, uint8_t, std::wstring &, uint32_t )> fElem;
		fElem = [&]( uint8_t _ui8E, uint8_t _ui8Sub, uint8_t _ui8Enum, std::wstring &_wsOut, uint32_t _ui32Depth ) -> bool {
			if ( _ui32Depth > 4 ) { return false; }
			auto fNeed = [&]( size_t _sN ) { return sPos + _sN <= sSize; };
			char szBuf[64];
			switch ( _ui8E ) {
				case 0x02 : {
					if ( !fNeed( 1 ) ) { return false; }
					_wsOut = pui8D[sPos++] ? _DEC_WS_FDFC4C8D_true : _DEC_WS_2BCD6830_false;
					return true;
				}
				case 0x03 : {
					if ( !fNeed( 2 ) ) { return false; }
					const wchar_t wcC = wchar_t( Le16( pui8D + sPos ) );
					sPos += 2;
					_wsOut = std::wstring( 1, L'\'' ) + std::wstring( 1, wcC ) + std::wstring( 1, L'\'' );
					return true;
				}
				case 0x04 : { if ( !fNeed( 1 ) ) { return false; } _wsOut = std::to_wstring( int8_t( pui8D[sPos] ) ); sPos += 1; return true; }
				case 0x05 : { if ( !fNeed( 1 ) ) { return false; } _wsOut = std::to_wstring( pui8D[sPos] ); sPos += 1; return true; }
				case 0x06 : { if ( !fNeed( 2 ) ) { return false; } _wsOut = std::to_wstring( int16_t( Le16( pui8D + sPos ) ) ); sPos += 2; return true; }
				case 0x07 : { if ( !fNeed( 2 ) ) { return false; } _wsOut = std::to_wstring( Le16( pui8D + sPos ) ); sPos += 2; return true; }
				case 0x08 : { if ( !fNeed( 4 ) ) { return false; } _wsOut = std::to_wstring( int32_t( Le32( pui8D + sPos ) ) ); sPos += 4; return true; }
				case 0x09 : { if ( !fNeed( 4 ) ) { return false; } _wsOut = std::to_wstring( Le32( pui8D + sPos ) ); sPos += 4; return true; }
				case 0x0A : { if ( !fNeed( 8 ) ) { return false; } _wsOut = std::to_wstring( int64_t( Le64( pui8D + sPos ) ) ); sPos += 8; return true; }
				case 0x0B : { if ( !fNeed( 8 ) ) { return false; } _wsOut = std::to_wstring( Le64( pui8D + sPos ) ); sPos += 8; return true; }
				case 0x0C : {
					if ( !fNeed( 4 ) ) { return false; }
					float fV = 0.0f;
					std::memcpy( &fV, pui8D + sPos, 4 );
					sPos += 4;
					std::snprintf( szBuf, sizeof( szBuf ), _DEC_S_592992BB___9g.c_str(), double( fV ) );
					_wsOut = Utf8ToWide( reinterpret_cast<const uint8_t *>(szBuf), std::strlen( szBuf ) );
					return true;
				}
				case 0x0D : {
					if ( !fNeed( 8 ) ) { return false; }
					double dV = 0.0;
					std::memcpy( &dV, pui8D + sPos, 8 );
					sPos += 8;
					std::snprintf( szBuf, sizeof( szBuf ), _DEC_S_E996540C___17g.c_str(), dV );
					_wsOut = Utf8ToWide( reinterpret_cast<const uint8_t *>(szBuf), std::strlen( szBuf ) );
					return true;
				}
				case 0x0E : {}
				case 0x50 : {
					std::wstring wsS;
					bool bNull = false;
					if ( !fSerString( wsS, bNull ) ) { return false; }
					if ( bNull ) { _wsOut = _DEC_WS_25CBFC4F_null; }
					else if ( _ui8E == 0x50 ) { _wsOut = _DEC_WS_19D57877_typeof_ + wsS + std::wstring( 1, L')' ); }
					else { _wsOut = Literal( wsS ); }
					return true;
				}
				case 0x55 : {
					switch ( _ui8Enum ? _ui8Enum : ui8Guess ) {
						case 1 : { return fElem( 0x05, 0, 0, _wsOut, _ui32Depth + 1 ); }
						case 2 : { return fElem( 0x07, 0, 0, _wsOut, _ui32Depth + 1 ); }
						case 8 : { return fElem( 0x0A, 0, 0, _wsOut, _ui32Depth + 1 ); }
						default : { return fElem( 0x08, 0, 0, _wsOut, _ui32Depth + 1 ); }
					}
				}
				case 0x1C : {}
				case 0x51 : {
					if ( !fNeed( 1 ) ) { return false; }
					uint8_t ui8T = pui8D[sPos++];
					uint8_t ui8S = 0;
					if ( ui8T == 0x1D ) {
						if ( !fNeed( 1 ) ) { return false; }
						ui8S = pui8D[sPos++];
						if ( ui8S == 0x55 ) {
							std::wstring wsEnum;
							bool bNull = false;
							if ( !fSerString( wsEnum, bNull ) ) { return false; }
						}
					}
					else if ( ui8T == 0x55 ) {
						std::wstring wsEnum;
						bool bNull = false;
						if ( !fSerString( wsEnum, bNull ) ) { return false; }
					}
					return fElem( ui8T, ui8S, 0, _wsOut, _ui32Depth + 1 );
				}
				case 0x1D : {
					if ( !fNeed( 4 ) ) { return false; }
					const uint32_t ui32N = Le32( pui8D + sPos );
					sPos += 4;
					if ( ui32N == 0xFFFFFFFF ) {
						_wsOut = _DEC_WS_25CBFC4F_null;
						return true;
					}
					if ( ui32N > sSize ) { return false; }
					std::vector<std::wstring> vItems;
					for ( uint32_t I = 0; I < ui32N; ++I ) {
						std::wstring wsItem;
						if ( !fElem( _ui8Sub, 0, _ui8Enum, wsItem, _ui32Depth + 1 ) ) { return false; }
						if ( vItems.size() < 16 ) { vItems.push_back( wsItem ); }
					}
					if ( ui32N > 16 ) { vItems.push_back( _DEC_WS_5111434A____ ); }
					_wsOut = _DEC_WS_D6A6DC6B_new_____ + Joined( vItems, Comma() ) + std::wstring( 1, L' ' ) + std::wstring( 1, L'}' );
					return true;
				}
				default : { return false; }
			}
		};
		auto fPass = [&]( std::vector<std::wstring> &_vArgs ) -> bool {
			sPos = 2;
			for ( size_t I = 0; I < vTypes.size(); ++I ) {
				std::wstring wsV;
				if ( !fElem( vTypes[I][0], vTypes[I][1], vTypes[I][2], wsV, 0 ) ) { return false; }
				_vArgs.push_back( wsV );
			}
			if ( sPos + 2 <= sSize ) {
				const uint16_t ui16Named = Le16( pui8D + sPos );
				sPos += 2;
				for ( uint16_t I = 0; I < ui16Named; ++I ) {
					if ( sPos + 2 > sSize ) { return false; }
					++sPos;
					uint8_t ui8T = pui8D[sPos++];
					uint8_t ui8S = 0;
					if ( ui8T == 0x1D ) {
						if ( sPos >= sSize ) { return false; }
						ui8S = pui8D[sPos++];
					}
					if ( ui8T == 0x55 || ui8S == 0x55 ) {
						std::wstring wsEnum;
						bool bNull = false;
						if ( !fSerString( wsEnum, bNull ) ) { return false; }
					}
					std::wstring wsName, wsV;
					bool bNull = false;
					if ( !fSerString( wsName, bNull ) ) { return false; }
					if ( !fElem( ui8T, ui8S, 0, wsV, 0 ) ) { return false; }
					_vArgs.push_back( wsName + _DEC_WS_968AF784____ + wsV );
				}
			}
			return sPos == sSize;
		};
		static const uint8_t s_ui8Guesses[4] = { 4, 1, 2, 8 };
		for ( uint8_t ui8G : s_ui8Guesses ) {
			ui8Guess = ui8G;
			std::vector<std::wstring> vArgs;
			if ( fPass( vArgs ) ) {
				_wsText = Joined( vArgs, Comma() );
				return true;
			}
		}
		return false;
	}

	/**
	 * Reads the data of an embedded resource.
	 *
	 * \param _sResource The index in Resources().
	 * \param _vData Receives the bytes.
	 * \return Returns true if the data was read.
	 **/
	bool CPeDotNet::ResourceData( size_t _sResource, std::vector<uint8_t> &_vData ) const {
		_vData.clear();
		if ( _sResource >= m_vResources.size() || !m_ppoPe ) { return false; }
		const MX_RESOURCE & rRes = m_vResources[_sResource];
		if ( !rRes.bEmbedded || !rRes.bValid ) { return false; }
		try {
			_vData.resize( rRes.ui32Size );
		}
		catch ( ... ) { return false; }
		if ( rRes.ui32Size && !m_ppoPe->ReadFileBytes( rRes.ui64FileOffset, _vData.data(), rRes.ui32Size ) ) {
			_vData.clear();
			return false;
		}
		return true;
	}

	/**
	 * Gets the public key token of a public key or token blob.
	 *
	 * \param _vKey The key (or an 8-byte token).
	 * \return Returns the token as 16 hexadecimal digits.
	 **/
	std::wstring CPeDotNet::TokenOfKey( const std::vector<uint8_t> &_vKey ) {
		std::wstring wsRet;
		if ( _vKey.empty() ) { return wsRet; }
		uint8_t ui8Token[8] = {};
		if ( _vKey.size() == 8 ) { std::memcpy( ui8Token, _vKey.data(), 8 ); }
		else {
			CHashes::MX_SHA1 sSha;
			sSha.Update( _vKey.data(), _vKey.size() );
			uint8_t ui8Digest[20];
			sSha.Final( ui8Digest );
			for ( size_t I = 0; I < 8; ++I ) { ui8Token[I] = ui8Digest[19-I]; }
		}
		for ( size_t I = 0; I < 8; ++I ) { wsRet += Hex( ui8Token[I], 2 ).substr( 2 ); }
		for ( auto & aC : wsRet ) {
			if ( aC >= L'A' && aC <= L'F' ) { aC = wchar_t( aC + 32 ); }
		}
		return wsRet;
	}

	/**
	 * Gets the assembly identity (name, version, culture, public key token).
	 *
	 * \return Returns the display name, or the module name for a module.
	 **/
	std::wstring CPeDotNet::AssemblyName() const {
		if ( !Rows( MX_T_ASSEMBLY ) ) { return Rows( MX_T_MODULE ) ? String( Value( MX_T_MODULE, 1, 1 ) ) : std::wstring(); }
		const std::wstring wsDot( 1, L'.' );
		std::wstring wsRet = String( Value( MX_T_ASSEMBLY, 1, 7 ) ) + _DEC_WS_20F698F1___Version_ + Dec( Value( MX_T_ASSEMBLY, 1, 1 ) ) + wsDot + Dec( Value( MX_T_ASSEMBLY, 1, 2 ) ) + wsDot +
			Dec( Value( MX_T_ASSEMBLY, 1, 3 ) ) + wsDot + Dec( Value( MX_T_ASSEMBLY, 1, 4 ) );
		const std::wstring wsCulture = String( Value( MX_T_ASSEMBLY, 1, 8 ) );
		wsRet += _DEC_WS_154A8544___Culture_ + (wsCulture.size() ? wsCulture : std::wstring( _DEC_WS_A424E5F0_neutral ));
		wsRet += _DEC_WS_E7ECCF52___PublicKeyToken_ + (m_wsToken.size() ? m_wsToken : std::wstring( _DEC_WS_25CBFC4F_null ));
		return wsRet;
	}

	/**
	 * Gets the display name of an AssemblyRef row.
	 *
	 * \param _ui32Row The row.
	 * \return Returns the display name.
	 **/
	std::wstring CPeDotNet::AssemblyRefName( uint32_t _ui32Row ) const {
		if ( !_ui32Row || _ui32Row > Rows( MX_T_ASSEMBLYREF ) ) { return std::wstring(); }
		const std::wstring wsDot( 1, L'.' );
		std::wstring wsRet = String( Value( MX_T_ASSEMBLYREF, _ui32Row, 6 ) ) + _DEC_WS_20F698F1___Version_ + Dec( Value( MX_T_ASSEMBLYREF, _ui32Row, 0 ) ) + wsDot + Dec( Value( MX_T_ASSEMBLYREF, _ui32Row, 1 ) ) + wsDot +
			Dec( Value( MX_T_ASSEMBLYREF, _ui32Row, 2 ) ) + wsDot + Dec( Value( MX_T_ASSEMBLYREF, _ui32Row, 3 ) );
		const std::wstring wsCulture = String( Value( MX_T_ASSEMBLYREF, _ui32Row, 7 ) );
		wsRet += _DEC_WS_154A8544___Culture_ + (wsCulture.size() ? wsCulture : std::wstring( _DEC_WS_A424E5F0_neutral ));
		std::vector<uint8_t> vKey;
		Blob( Value( MX_T_ASSEMBLYREF, _ui32Row, 5 ), vKey );
		const std::wstring wsTok = TokenOfKey( vKey );
		wsRet += _DEC_WS_E7ECCF52___PublicKeyToken_ + (wsTok.size() ? wsTok : std::wstring( _DEC_WS_25CBFC4F_null ));
		return wsRet;
	}

	/**
	 * Gets the name of a table.
	 *
	 * \param _ui8Table The table.
	 * \return Returns the name.
	 **/
	std::wstring CPeDotNet::TableName( uint8_t _ui8Table ) {
		if ( _ui8Table < MX_T_KNOWN ) {
			const std::vector<std::wstring> vNames = Split( _DEC_WS_98CFF574_Module_TypeRef_TypeDef_FieldPtr_Field_MethodPtr_MethodDef_ParamPtr_Param_InterfaceImpl_MemberRef_Constant_CustomAttribute_FieldMarshal_DeclSecurity_ClassLayout_FieldLayout_StandAloneSig_EventMap_EventPtr_Event_PropertyMap_PropertyPtr_Property_MethodSemantics_MethodImpl_ModuleRef_TypeSpec_ImplMap_FieldRVA_EncLog_EncMap_Assembly_AssemblyProcessor_AssemblyOS_AssemblyRef_AssemblyRefProcessor_AssemblyRefOS_File_ExportedType_ManifestResource_NestedClass_GenericParam_MethodSpec_GenericParamConstraint );
			if ( _ui8Table < vNames.size() ) { return vNames[_ui8Table]; }
		}
		if ( _ui8Table == 0x70 ) { return _DEC_WS_9912B79F_String; }
		if ( _ui8Table >= 0x30 && _ui8Table <= 0x37 ) {
			const std::vector<std::wstring> vPdb = Split( _DEC_WS_E836D0D0_Document_MethodDebugInformation_LocalScope_LocalVariable_LocalConstant_ImportScope_StateMachineMethod_CustomDebugInformation );
			return vPdb[_ui8Table-0x30];
		}
		return _DEC_WS_71890759_Table_ + Hex( _ui8Table, 2 );
	}

	/**
	 * Gets the number of columns of a table.
	 *
	 * \param _ui8Table The table.
	 * \return Returns the number of columns (0 for unknown tables).
	 **/
	size_t CPeDotNet::ColumnCount( uint8_t _ui8Table ) { return _ui8Table < MX_T_KNOWN ? g_ui8Columns[_ui8Table] : 0; }

	/**
	 * Gets the name of a column.
	 *
	 * \param _ui8Table The table.
	 * \param _sColumn The column.
	 * \return Returns the name.
	 **/
	std::wstring CPeDotNet::ColumnName( uint8_t _ui8Table, size_t _sColumn ) {
		std::wstring wsList;
		switch ( _ui8Table ) {
			case MX_T_MODULE : { wsList = _DEC_WS_32C53865_Generation_Name_Mvid_EncId_EncBaseId; break; }
			case MX_T_TYPEREF : { wsList = _DEC_WS_E034C8CC_ResolutionScope_TypeName_TypeNamespace; break; }
			case MX_T_TYPEDEF : { wsList = _DEC_WS_E78392F2_Flags_TypeName_TypeNamespace_Extends_FieldList_MethodList; break; }
			case MX_T_FIELDPTR : { wsList = _DEC_WS_9A346A5C_Field; break; }
			case MX_T_FIELD : { wsList = _DEC_WS_04136B54_Flags_Name_Signature; break; }
			case MX_T_METHODPTR : { wsList = _DEC_WS_59F53F56_Method; break; }
			case MX_T_METHODDEF : { wsList = _DEC_WS_9C18A021_RVA_ImplFlags_Flags_Name_Signature_ParamList; break; }
			case MX_T_PARAMPTR : { wsList = _DEC_WS_653B538D_Param; break; }
			case MX_T_PARAM : { wsList = _DEC_WS_F04EDE0B_Flags_Sequence_Name; break; }
			case MX_T_INTERFACEIMPL : { wsList = _DEC_WS_4861F144_Class_Interface; break; }
			case MX_T_MEMBERREF : { wsList = _DEC_WS_4BC005F9_Class_Name_Signature; break; }
			case MX_T_CONSTANT : { wsList = _DEC_WS_2BDEDFB1_Type_Parent_Value; break; }
			case MX_T_CUSTOMATTRIBUTE : { wsList = _DEC_WS_1E710E20_Parent_Type_Value; break; }
			case MX_T_FIELDMARSHAL : { wsList = _DEC_WS_91F4EF6C_Parent_NativeType; break; }
			case MX_T_DECLSECURITY : { wsList = _DEC_WS_BE17C963_Action_Parent_PermissionSet; break; }
			case MX_T_CLASSLAYOUT : { wsList = _DEC_WS_323FD5A4_PackingSize_ClassSize_Parent; break; }
			case MX_T_FIELDLAYOUT : { wsList = _DEC_WS_38C03B59_Offset_Field; break; }
			case MX_T_STANDALONESIG : { wsList = _DEC_WS_2C7983E2_Signature; break; }
			case MX_T_EVENTMAP : { wsList = _DEC_WS_C1A563A4_Parent_EventList; break; }
			case MX_T_EVENTPTR : { wsList = _DEC_WS_FA6F25A3_Event; break; }
			case MX_T_EVENT : { wsList = _DEC_WS_E1D95E92_EventFlags_Name_EventType; break; }
			case MX_T_PROPERTYMAP : { wsList = _DEC_WS_0248FA87_Parent_PropertyList; break; }
			case MX_T_PROPERTYPTR : { wsList = _DEC_WS_72847E88_Property; break; }
			case MX_T_PROPERTY : { wsList = _DEC_WS_9524CDEE_Flags_Name_Type; break; }
			case MX_T_METHODSEMANTICS : { wsList = _DEC_WS_2795A51A_Semantics_Method_Association; break; }
			case MX_T_METHODIMPL : { wsList = _DEC_WS_5CAAC483_Class_MethodBody_MethodDeclaration; break; }
			case MX_T_MODULEREF : { wsList = _DEC_WS_FE11D138_Name; break; }
			case MX_T_TYPESPEC : { wsList = _DEC_WS_2C7983E2_Signature; break; }
			case MX_T_IMPLMAP : { wsList = _DEC_WS_1C95731F_MappingFlags_MemberForwarded_ImportName_ImportScope; break; }
			case MX_T_FIELDRVA : { wsList = _DEC_WS_E7E0A1DE_RVA_Field; break; }
			case MX_T_ENCLOG : { wsList = _DEC_WS_5E9A92C9_Token_FuncCode; break; }
			case MX_T_ENCMAP : { wsList = _DEC_WS_9EF68E3F_Token; break; }
			case MX_T_ASSEMBLY : { wsList = _DEC_WS_DD73B4E3_HashAlgId_MajorVersion_MinorVersion_BuildNumber_RevisionNumber_Flags_PublicKey_Name_Culture; break; }
			case MX_T_ASSEMBLYPROCESSOR : { wsList = _DEC_WS_AB31C4F3_Processor; break; }
			case MX_T_ASSEMBLYOS : { wsList = _DEC_WS_CB9504A8_OSPlatformID_OSMajorVersion_OSMinorVersion; break; }
			case MX_T_ASSEMBLYREF : { wsList = _DEC_WS_3913E3E4_MajorVersion_MinorVersion_BuildNumber_RevisionNumber_Flags_PublicKeyOrToken_Name_Culture_HashValue; break; }
			case MX_T_ASSEMBLYREFPROCESSOR : { wsList = _DEC_WS_C81B3833_Processor_AssemblyRef; break; }
			case MX_T_ASSEMBLYREFOS : { wsList = _DEC_WS_D88BC14E_OSPlatformID_OSMajorVersion_OSMinorVersion_AssemblyRef; break; }
			case MX_T_FILE : { wsList = _DEC_WS_94DB3A8E_Flags_Name_HashValue; break; }
			case MX_T_EXPORTEDTYPE : { wsList = _DEC_WS_5174F4AB_Flags_TypeDefId_TypeName_TypeNamespace_Implementation; break; }
			case MX_T_MANIFESTRESOURCE : { wsList = _DEC_WS_1571ACC4_Offset_Flags_Name_Implementation; break; }
			case MX_T_NESTEDCLASS : { wsList = _DEC_WS_F684D7B3_NestedClass_EnclosingClass; break; }
			case MX_T_GENERICPARAM : { wsList = _DEC_WS_8BB31EE5_Number_Flags_Owner_Name; break; }
			case MX_T_METHODSPEC : { wsList = _DEC_WS_83ED4889_Method_Instantiation; break; }
			case MX_T_GENERICPARAMCONSTRAINT : { wsList = _DEC_WS_54825BE8_Owner_Constraint; break; }
			default : { return std::wstring(); }
		}
		const std::vector<std::wstring> vNames = Split( wsList );
		return _sColumn < vNames.size() ? vNames[_sColumn] : std::wstring();
	}

	/**
	 * Gets the type of a column.
	 *
	 * \param _ui8Table The table.
	 * \param _sColumn The column.
	 * \param _ui8Arg Receives the table (MX_CT_TABLE) or coded index kind (MX_CT_CODED).
	 * \return Returns MX_COLUMN_TYPE.
	 **/
	uint8_t CPeDotNet::ColumnType( uint8_t _ui8Table, size_t _sColumn, uint8_t &_ui8Arg ) {
		_ui8Arg = 0;
		if ( _ui8Table >= MX_T_KNOWN || _sColumn >= g_ui8Columns[_ui8Table] ) { return MX_CT_U32; }
		_ui8Arg = g_cSchema[_ui8Table][_sColumn].ui8Arg;
		return g_cSchema[_ui8Table][_sColumn].ui8Type;
	}

	/**
	 * Decodes a coded index into a token.
	 *
	 * \param _ui8Coded The kind (MX_CODED_INDEX).
	 * \param _ui32Value The value.
	 * \return Returns the token, or 0.
	 **/
	uint32_t CPeDotNet::CodedToken( uint8_t _ui8Coded, uint32_t _ui32Value ) {
		if ( _ui8Coded >= MX_CI_TOTAL ) { return 0; }
		const uint32_t ui32Bits = g_ui8CodedBits[_ui8Coded];
		const uint32_t ui32Tag = _ui32Value & ((1U << ui32Bits) - 1);
		if ( ui32Tag >= g_ui8CodedCount[_ui8Coded] ) { return 0; }
		const uint8_t ui8Table = g_ui8CodedTables[_ui8Coded][ui32Tag];
		if ( ui8Table == NA ) { return 0; }
		return (uint32_t( ui8Table ) << 24) | ((_ui32Value >> ui32Bits) & 0xFFFFFF);
	}

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The number.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text with a 0x prefix.
	 **/
	std::wstring CPeDotNet::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsDigits;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wsDigits.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsDigits.size() < _ui32Digits ) { wsDigits.push_back( L'0' ); }
		std::reverse( wsDigits.begin(), wsDigits.end() );
		return _DEC_WS_C041DD02_0x + wsDigits;
	}

	/**
	 * Escapes a string for display as a C# literal.
	 *
	 * \param _wsText The string.
	 * \return Returns the quoted literal.
	 **/
	std::wstring CPeDotNet::Literal( const std::wstring &_wsText ) {
		std::wstring wsRet( 1, L'"' );
		const wchar_t wcSlash = L'\\';
		for ( wchar_t wcC : _wsText ) {
			switch ( wcC ) {
				case L'"' : { wsRet.push_back( wcSlash ); wsRet.push_back( L'"' ); break; }
				case L'\\' : { wsRet.push_back( wcSlash ); wsRet.push_back( wcSlash ); break; }
				case L'\n' : { wsRet.push_back( wcSlash ); wsRet.push_back( L'n' ); break; }
				case L'\r' : { wsRet.push_back( wcSlash ); wsRet.push_back( L'r' ); break; }
				case L'\t' : { wsRet.push_back( wcSlash ); wsRet.push_back( L't' ); break; }
				case L'\0' : { wsRet.push_back( wcSlash ); wsRet.push_back( L'0' ); break; }
				default : {
					if ( wcC < 0x20 || (wcC >= 0x7F && wcC < 0xA0) ) {
						wsRet.push_back( wcSlash );
						wsRet.push_back( L'u' );
						wsRet += Hex( wcC, 4 ).substr( 2 );
					}
					else { wsRet.push_back( wcC ); }
				}
			}
		}
		wsRet.push_back( L'"' );
		return wsRet;
	}

	/**
	 * Reads bytes at an RVA.
	 *
	 * \param _ui32Rva The RVA.
	 * \param _pvDst The destination.
	 * \param _ui32Size The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeDotNet::ReadRva( uint32_t _ui32Rva, void * _pvDst, uint32_t _ui32Size ) const {
		if ( !m_ppoPe ) { return false; }
		uint64_t ui64Off = 0;
		if ( !m_ppoPe->RvaToFileOffset( _ui32Rva, ui64Off ) ) { return false; }
		if ( ui64Off > m_ppoPe->FileSize() || _ui32Size > m_ppoPe->FileSize() - ui64Off ) { return false; }
		return m_ppoPe->ReadFileBytes( ui64Off, _pvDst, _ui32Size );
	}

	/**
	 * Decodes the metadata root and the streams.
	 *
	 * \return Returns true if the root is valid.
	 **/
	bool CPeDotNet::ParseRoot() {
		const uint8_t * pui8M = m_vMeta.data();
		const size_t sSize = m_vMeta.size();
		if ( sSize < 20 || Le32( pui8M ) != 0x424A5342 ) {
			AddFinding( MX_S_ERROR, _DEC_WS_81AA0002_The_metadata_root_does_not_start_with_the____BSJB____signature_ );
			return false;
		}
		m_ui16MetaMajor = Le16( pui8M + 4 );
		m_ui16MetaMinor = Le16( pui8M + 6 );
		const uint32_t ui32VerLen = Le32( pui8M + 12 );
		if ( ui32VerLen > 255 || 16 + size_t( ui32VerLen ) + 4 > sSize ) {
			AddFinding( MX_S_ERROR, _DEC_WS_C6D1FD35_The_version_string_of_the_metadata_root_is_too_long_ );
			return false;
		}
		size_t sVer = 0;
		while ( sVer < ui32VerLen && pui8M[16+sVer] ) { ++sVer; }
		m_wsVersion = Utf8ToWide( pui8M + 16, sVer );
		size_t sPos = 16 + ((size_t( ui32VerLen ) + 3) & ~size_t( 3 ));
		if ( sPos + 4 > sSize ) { return false; }
		const uint16_t ui16Streams = Le16( pui8M + sPos + 2 );
		sPos += 4;
		for ( uint16_t I = 0; I < ui16Streams && I < 64; ++I ) {
			if ( sPos + 8 > sSize ) {
				AddFinding( MX_S_ERROR, _DEC_WS_425B4A02_The_stream_headers_run_past_the_end_of_the_metadata_ );
				break;
			}
			MX_STREAM sStream;
			sStream.ui32Offset = Le32( pui8M + sPos );
			sStream.ui32Size = Le32( pui8M + sPos + 4 );
			sStream.ui64HeaderOffset = m_ui64MetaOffset + sPos;
			sPos += 8;
			size_t sLen = 0;
			while ( sPos + sLen < sSize && sLen < 32 && pui8M[sPos+sLen] ) { ++sLen; }
			sStream.wsName = Utf8ToWide( pui8M + sPos, sLen );
			sPos += (sLen + 4) & ~size_t( 3 );
			sStream.ui64FileOffset = m_ui64MetaOffset + sStream.ui32Offset;
			sStream.bValid = uint64_t( sStream.ui32Offset ) + sStream.ui32Size <= sSize;
			if ( !sStream.bValid ) {
				AddFinding( MX_S_ERROR, _DEC_WS_602F7A87_The_stream____ + sStream.wsName + _DEC_WS_A6C06938_____lies_outside_the_metadata_ );
				if ( sStream.ui32Offset < sSize ) {
					sStream.ui32Size = uint32_t( sSize - sStream.ui32Offset );
					sStream.bValid = true;
				}
			}
			m_vStreams.push_back( sStream );
		}
		if ( ui16Streams > 64 ) { AddFinding( MX_S_WARNING, _DEC_WS_7DFF1B20_The_metadata_root_declares_more_than_64_streams__only_the_first_64_were_read_ ); }
		return true;
	}

	/**
	 * Gets the size of an index into a table.
	 *
	 * \param _ui8Table The table.
	 * \return Returns 2 or 4.
	 **/
	uint32_t CPeDotNet::TableIndexSize( uint8_t _ui8Table ) const { return Rows( _ui8Table ) < 0x10000 ? 2 : 4; }

	/**
	 * Gets the size of a coded index.
	 *
	 * \param _ui8Coded The kind.
	 * \return Returns 2 or 4.
	 **/
	uint32_t CPeDotNet::CodedIndexSize( uint8_t _ui8Coded ) const {
		uint32_t ui32Max = 0;
		for ( uint32_t I = 0; I < g_ui8CodedCount[_ui8Coded]; ++I ) {
			const uint8_t ui8T = g_ui8CodedTables[_ui8Coded][I];
			if ( ui8T != NA ) { ui32Max = std::max( ui32Max, Rows( ui8T ) ); }
		}
		return ui32Max < (1U << (16 - g_ui8CodedBits[_ui8Coded])) ? 2 : 4;
	}

	/**
	 * Decodes the tables stream.
	 *
	 * \param _sStream The stream.
	 * \return Returns true if the tables were decoded.
	 **/
	bool CPeDotNet::ParseTables( size_t _sStream ) {
		const MX_STREAM & sS = m_vStreams[_sStream];
		const uint8_t * pui8T = m_vMeta.data() + sS.ui32Offset;
		const size_t sSize = sS.ui32Size;
		if ( sSize < 24 ) {
			AddFinding( MX_S_ERROR, _DEC_WS_FF3D228F_The_tables_stream_is_too_small_ );
			return false;
		}
		m_ui8TablesMajor = pui8T[4];
		m_ui8TablesMinor = pui8T[5];
		m_ui8HeapSizes = pui8T[6];
		const uint64_t ui64Valid = Le64( pui8T + 8 );
		const uint64_t ui64Sorted = Le64( pui8T + 16 );
		size_t sPos = 24;
		for ( uint8_t I = 0; I < MX_T_MAX; ++I ) {
			if ( !((ui64Valid >> I) & 1) ) { continue; }
			if ( sPos + 4 > sSize ) {
				AddFinding( MX_S_ERROR, _DEC_WS_7A70FCE1_The_row_counts_run_past_the_end_of_the_tables_stream_ );
				return false;
			}
			m_tTables[I].bPresent = true;
			m_tTables[I].bSorted = ((ui64Sorted >> I) & 1) != 0;
			m_tTables[I].ui32Rows = Le32( pui8T + sPos );
			sPos += 4;
		}
		if ( m_ui8HeapSizes & 0x40 ) { sPos += 4; }
		bool bUnknown = false;
		for ( uint8_t I = MX_T_KNOWN; I < MX_T_MAX; ++I ) { bUnknown = bUnknown || m_tTables[I].bPresent; }
		const uint32_t ui32Str = (m_ui8HeapSizes & 0x01) ? 4 : 2;
		const uint32_t ui32Guid = (m_ui8HeapSizes & 0x02) ? 4 : 2;
		const uint32_t ui32Blob = (m_ui8HeapSizes & 0x04) ? 4 : 2;
		for ( uint8_t I = 0; I < MX_T_KNOWN; ++I ) {
			MX_TABLE & tT = m_tTables[I];
			uint32_t ui32Row = 0;
			uint32_t ui32Sizes[9] = {};
			for ( size_t C = 0; C < g_ui8Columns[I]; ++C ) {
				const MX_COL & cCol = g_cSchema[I][C];
				switch ( cCol.ui8Type ) {
					case MX_CT_U16 : { ui32Sizes[C] = 2; break; }
					case MX_CT_U32 : { ui32Sizes[C] = 4; break; }
					case MX_CT_STRING : { ui32Sizes[C] = ui32Str; break; }
					case MX_CT_GUID : { ui32Sizes[C] = ui32Guid; break; }
					case MX_CT_BLOB : { ui32Sizes[C] = ui32Blob; break; }
					case MX_CT_TABLE : { ui32Sizes[C] = TableIndexSize( cCol.ui8Arg ); break; }
					default : { ui32Sizes[C] = CodedIndexSize( cCol.ui8Arg ); }
				}
				ui32Row += ui32Sizes[C];
			}
			tT.ui32RowSize = ui32Row;
			if ( !tT.ui32Rows ) { continue; }
			tT.ui64FileOffset = sS.ui64FileOffset + sPos;
			const uint64_t ui64Bytes = uint64_t( tT.ui32Rows ) * ui32Row;
			if ( sPos + ui64Bytes > sSize ) {
				const uint32_t ui32Fit = uint32_t( (sSize - std::min( sPos, sSize )) / ui32Row );
				AddFinding( MX_S_ERROR, _DEC_WS_000B625B_The_ + TableName( I ) + _DEC_WS_03B7447C__table_declares_ + Dec( tT.ui32Rows ) + _DEC_WS_15F42095__rows__but_only_ + Dec( ui32Fit ) + _DEC_WS_DADE0A03__fit_in_the_tables_stream__the_remaining_tables_were_not_decoded_ );
				tT.ui32Rows = ui32Fit;
				for ( uint8_t J = uint8_t( I + 1 ); J < MX_T_MAX; ++J ) { m_tTables[J].ui32Rows = 0; }
			}
			try {
				tT.vData.resize( size_t( tT.ui32Rows ) * g_ui8Columns[I] );
			}
			catch ( ... ) {
				AddFinding( MX_S_ERROR, _DEC_WS_0F7983C3_There_is_not_enough_memory_to_decode_the_ + TableName( I ) + _DEC_WS_728E6829__table_ );
				tT.ui32Rows = 0;
				return I > 0;
			}
			size_t sIdx = 0;
			for ( uint32_t R = 0; R < tT.ui32Rows; ++R ) {
				for ( size_t C = 0; C < g_ui8Columns[I]; ++C ) {
					tT.vData[sIdx++] = ui32Sizes[C] == 2 ? Le16( pui8T + sPos ) : Le32( pui8T + sPos );
					sPos += ui32Sizes[C];
				}
			}
		}
		if ( bUnknown ) { AddFinding( MX_S_WARNING, _DEC_WS_46E801EA_The_tables_stream_marks_tables_that_are_not_defined_by_ECMA_335_as_present__they_were_not_decoded_ ); }
		if ( !Rows( MX_T_MODULE ) ) { AddFinding( MX_S_WARNING, _DEC_WS_1EC49C38_The_Module_table_is_empty__every_module_must_have_exactly_one_Module_row_ ); }
		else if ( Rows( MX_T_MODULE ) > 1 ) { AddFinding( MX_S_WARNING, _DEC_WS_9DC54715_The_Module_table_has_more_than_one_row_ ); }
		if ( Rows( MX_T_ASSEMBLY ) > 1 ) { AddFinding( MX_S_WARNING, _DEC_WS_8ECF6D3C_The_Assembly_table_has_more_than_one_row_ ); }
		return true;
	}

	/**
	 * Builds the owner and nesting maps.
	 **/
	void CPeDotNet::BuildMaps() {
		const uint32_t ui32Types = Rows( MX_T_TYPEDEF );
		m_vMethodOwner.assign( size_t( Rows( MX_T_METHODDEF ) ) + 1, 0 );
		m_vFieldOwner.assign( size_t( Rows( MX_T_FIELD ) ) + 1, 0 );
		m_vEnclosing.assign( size_t( ui32Types ) + 1, 0 );
		uint64_t ui64Budget = (uint64_t( Rows( MX_T_METHODDEF ) ) + Rows( MX_T_FIELD )) * 2 + 1024;
		bool bOverlap = false;
		for ( uint32_t T = 1; T <= ui32Types && ui64Budget; ++T ) {
			for ( uint32_t ui32M : ListRange( MX_T_TYPEDEF, T, 5, MX_T_METHODDEF ) ) {
				if ( !ui64Budget-- ) { break; }
				if ( m_vMethodOwner[ui32M] ) { bOverlap = true; }
				else { m_vMethodOwner[ui32M] = T; }
			}
			for ( uint32_t ui32F : ListRange( MX_T_TYPEDEF, T, 4, MX_T_FIELD ) ) {
				if ( !ui64Budget-- ) { break; }
				if ( m_vFieldOwner[ui32F] ) { bOverlap = true; }
				else { m_vFieldOwner[ui32F] = T; }
			}
		}
		if ( bOverlap || !ui64Budget ) { AddFinding( MX_S_WARNING, _DEC_WS_D2DE43AA_The_field_or_method_lists_of_the_TypeDef_table_overlap__the_lists_are_not_in_ascending_order_ ); }
		for ( uint32_t I = 1; I <= Rows( MX_T_NESTEDCLASS ); ++I ) {
			const uint32_t ui32Nested = Value( MX_T_NESTEDCLASS, I, 0 );
			const uint32_t ui32Outer = Value( MX_T_NESTEDCLASS, I, 1 );
			if ( ui32Nested && ui32Nested <= ui32Types && ui32Outer <= ui32Types && ui32Outer != ui32Nested ) { m_vEnclosing[ui32Nested] = ui32Outer; }
		}
		for ( uint32_t I = 1; I <= ui32Types; ++I ) {
			uint32_t ui32Cur = m_vEnclosing[I];
			for ( uint32_t D = 0; D < 32 && ui32Cur; ++D ) {
				if ( ui32Cur == I ) {
					m_vEnclosing[I] = 0;
					AddFinding( MX_S_WARNING, _DEC_WS_89CC2F5C_The_NestedClass_table_contains_a_cycle_ );
					break;
				}
				ui32Cur = m_vEnclosing[ui32Cur];
			}
		}
		m_vGenerics.clear();
		m_vGenerics.reserve( Rows( MX_T_GENERICPARAM ) );
		for ( uint32_t I = 1; I <= Rows( MX_T_GENERICPARAM ); ++I ) {
			const uint32_t ui32Owner = CodedToken( MX_CI_TYPEORMETHODDEF, Value( MX_T_GENERICPARAM, I, 2 ) );
			if ( ui32Owner ) { m_vGenerics.push_back( std::make_pair( ui32Owner, I ) ); }
		}
		std::sort( m_vGenerics.begin(), m_vGenerics.end() );
	}

	/**
	 * Decodes the manifest resources.
	 **/
	void CPeDotNet::ParseResources() {
		for ( uint32_t I = 1; I <= Rows( MX_T_MANIFESTRESOURCE ) && I <= 65536; ++I ) {
			MX_RESOURCE rRes;
			rRes.ui32Row = I;
			rRes.ui32Offset = Value( MX_T_MANIFESTRESOURCE, I, 0 );
			rRes.ui32Flags = Value( MX_T_MANIFESTRESOURCE, I, 1 );
			rRes.wsName = String( Value( MX_T_MANIFESTRESOURCE, I, 2 ) );
			const uint32_t ui32Impl = CodedToken( MX_CI_IMPLEMENTATION, Value( MX_T_MANIFESTRESOURCE, I, 3 ) );
			rRes.bEmbedded = (ui32Impl & 0xFFFFFF) == 0;
			if ( !rRes.bEmbedded ) { rRes.wsLocation = RowName( uint8_t( ui32Impl >> 24 ), ui32Impl & 0xFFFFFF ); }
			else {
				const MX_DIR & dRes = m_chHeader.dResources;
				uint8_t ui8Len[4] = {};
				if ( dRes.ui32Rva && uint64_t( rRes.ui32Offset ) + 4 <= dRes.ui32Size && ReadRva( dRes.ui32Rva + rRes.ui32Offset, ui8Len, 4 ) ) {
					rRes.ui32Size = Le32( ui8Len );
					uint64_t ui64Off = 0;
					rRes.bValid = uint64_t( rRes.ui32Offset ) + 4 + rRes.ui32Size <= dRes.ui32Size && m_ppoPe->RvaToFileOffset( dRes.ui32Rva + rRes.ui32Offset + 4, ui64Off ) &&
						ui64Off + rRes.ui32Size <= m_ppoPe->FileSize();
					rRes.ui64FileOffset = ui64Off;
				}
				if ( !rRes.bValid ) { AddFinding( MX_S_WARNING, _DEC_WS_4B15D5A8_The_data_of_the_resource____ + rRes.wsName + _DEC_WS_4DAA4B36_____lies_outside_the_resources_directory_ ); }
				else if ( rRes.ui32Size >= 4 ) {
					uint8_t ui8Magic[4] = {};
					if ( m_ppoPe->ReadFileBytes( rRes.ui64FileOffset, ui8Magic, 4 ) && Le32( ui8Magic ) == 0xBEEFCACE && rRes.ui32Size <= 64 * 1024 * 1024 ) {
						std::vector<uint8_t> vData;
						try {
							vData.resize( rRes.ui32Size );
							if ( m_ppoPe->ReadFileBytes( rRes.ui64FileOffset, vData.data(), rRes.ui32Size ) ) {
								rRes.bResourcesFile = true;
								ParseResourcesFile( vData, rRes );
							}
						}
						catch ( ... ) {}
					}
				}
			}
			m_vResources.push_back( rRes );
		}
	}

	/**
	 * Decodes the entries of a .resources file.
	 *
	 * \param _vData The file.
	 * \param _rResource Receives the entries.
	 **/
	void CPeDotNet::ParseResourcesFile( const std::vector<uint8_t> &_vData, MX_RESOURCE &_rResource ) const {
		const uint8_t * pui8D = _vData.data();
		const size_t sSize = _vData.size();
		size_t sPos = 0;
		auto fI32 = [&]( int32_t &_i32V ) -> bool {
			if ( sPos + 4 > sSize ) { return false; }
			_i32V = int32_t( Le32( pui8D + sPos ) );
			sPos += 4;
			return true;
		};
		auto f7Bit = [&]( uint32_t &_ui32V ) -> bool {
			_ui32V = 0;
			for ( uint32_t S = 0; S < 35; S += 7 ) {
				if ( sPos >= sSize ) { return false; }
				const uint8_t ui8B = pui8D[sPos++];
				_ui32V |= uint32_t( ui8B & 0x7F ) << S;
				if ( !(ui8B & 0x80) ) { return true; }
			}
			return false;
		};
		int32_t i32Magic = 0, i32HdrVer = 0, i32Skip = 0, i32Ver = 0, i32Count = 0, i32Types = 0;
		if ( !fI32( i32Magic ) || !fI32( i32HdrVer ) || !fI32( i32Skip ) || i32Skip < 0 || sPos + size_t( i32Skip ) > sSize ) { return; }
		sPos += size_t( i32Skip );
		if ( !fI32( i32Ver ) || !fI32( i32Count ) || !fI32( i32Types ) || i32Count < 0 || i32Types < 0 || i32Count > 1000000 || i32Types > 100000 ) { return; }
		std::vector<std::wstring> vTypes;
		for ( int32_t I = 0; I < i32Types; ++I ) {
			uint32_t ui32Len = 0;
			if ( !f7Bit( ui32Len ) || sPos + ui32Len > sSize ) { return; }
			std::wstring wsT = Utf8ToWide( pui8D + sPos, ui32Len );
			const size_t sComma = wsT.find( L',' );
			if ( sComma != std::wstring::npos ) { wsT.erase( sComma ); }
			vTypes.push_back( wsT );
			sPos += ui32Len;
		}
		while ( sPos & 7 ) { ++sPos; }
		if ( sPos + size_t( i32Count ) * 8 + 4 > sSize ) { return; }
		const size_t sPositions = sPos + size_t( i32Count ) * 4;
		sPos = sPositions + size_t( i32Count ) * 4;
		int32_t i32DataSection = 0;
		if ( !fI32( i32DataSection ) || i32DataSection < 0 || size_t( i32DataSection ) > sSize ) { return; }
		const size_t sNames = sPos;
		const std::vector<std::wstring> vPrim = Split( _DEC_WS_9212F057_null_string_bool_char_byte_sbyte_short_ushort_int_uint_long_ulong_float_double_decimal_DateTime_TimeSpan );
		for ( int32_t I = 0; I < i32Count; ++I ) {
			const int32_t i32NamePos = int32_t( Le32( pui8D + sPositions + size_t( I ) * 4 ) );
			if ( i32NamePos < 0 ) { return; }
			sPos = sNames + size_t( i32NamePos );
			uint32_t ui32Len = 0;
			if ( !f7Bit( ui32Len ) || sPos + ui32Len + 4 > sSize ) { return; }
			MX_RESOURCE_ENTRY reEntry;
			for ( uint32_t C = 0; C + 1 < ui32Len; C += 2 ) { reEntry.wsName.push_back( wchar_t( Le16( pui8D + sPos + C ) ) ); }
			sPos += ui32Len;
			reEntry.ui32DataOffset = Le32( pui8D + sPos );
			const size_t sValue = size_t( i32DataSection ) + reEntry.ui32DataOffset;
			if ( sValue < sSize ) {
				sPos = sValue;
				uint32_t ui32Code = 0;
				if ( i32Ver >= 2 ) {
					if ( f7Bit( ui32Code ) ) {
						if ( ui32Code < vPrim.size() ) { reEntry.wsType = vPrim[ui32Code]; }
						else if ( ui32Code == 0x20 ) { reEntry.wsType = _DEC_WS_E6E81A9A_byte__; }
						else if ( ui32Code == 0x21 ) { reEntry.wsType = _DEC_WS_F745BB2A_Stream; }
						else if ( ui32Code >= 0x40 && ui32Code - 0x40 < vTypes.size() ) { reEntry.wsType = vTypes[ui32Code-0x40]; }
						else { reEntry.wsType = _DEC_WS_6464C2B0__; }
					}
				}
				else {
					uint32_t ui32Idx = 0;
					if ( f7Bit( ui32Idx ) && ui32Idx < vTypes.size() ) { reEntry.wsType = vTypes[ui32Idx]; }
				}
			}
			_rResource.vEntries.push_back( reEntry );
		}
		std::vector<uint32_t> vOffsets;
		for ( const auto & aE : _rResource.vEntries ) { vOffsets.push_back( aE.ui32DataOffset ); }
		std::sort( vOffsets.begin(), vOffsets.end() );
		const uint32_t ui32DataSize = uint32_t( sSize - size_t( i32DataSection ) );
		for ( auto & aE : _rResource.vEntries ) {
			auto aIt = std::upper_bound( vOffsets.begin(), vOffsets.end(), aE.ui32DataOffset );
			const uint32_t ui32Next = aIt == vOffsets.end() ? ui32DataSize : (*aIt);
			aE.ui32Size = ui32Next > aE.ui32DataOffset ? ui32Next - aE.ui32DataOffset : 0;
		}
	}

	/**
	 * Decodes the strong-name signature, the v-table fix-ups, and the ReadyToRun header.
	 **/
	void CPeDotNet::ParseExtras() {
		const MX_DIR & dSn = m_chHeader.dStrongName;
		if ( dSn.ui32Rva && dSn.ui32Size ) {
			std::vector<uint8_t> vSn( std::min<uint32_t>( dSn.ui32Size, 65536 ) );
			if ( ReadRva( dSn.ui32Rva, vSn.data(), uint32_t( vSn.size() ) ) ) { m_bSnEmpty = std::all_of( vSn.begin(), vSn.end(), []( uint8_t _ui8B ) { return _ui8B == 0; } ); }
			else { AddFinding( MX_S_WARNING, _DEC_WS_24710739_The_strong_name_signature_lies_outside_the_file_ ); }
		}
		if ( Rows( MX_T_ASSEMBLY ) ) {
			std::vector<uint8_t> vKey;
			if ( Blob( Value( MX_T_ASSEMBLY, 1, 6 ), vKey ) ) { m_wsToken = TokenOfKey( vKey ); }
		}
		if ( (m_chHeader.ui32Flags & MX_CF_STRONGNAMESIGNED) && (!dSn.ui32Size || m_bSnEmpty) ) { AddFinding( MX_S_WARNING, _DEC_WS_11924F92_The_assembly_is_marked_strong_name_signed__but_its_signature_is_empty__delay_signed_or_test_signed__ ); }
		else if ( dSn.ui32Size && m_bSnEmpty ) { AddFinding( MX_S_INFO, _DEC_WS_7CC3FFE2_The_assembly_reserves_space_for_a_strong_name_signature_but_is_not_signed__delay_signed__ ); }
		if ( m_wsToken.size() && !dSn.ui32Size ) { AddFinding( MX_S_INFO, _DEC_WS_400D20DB_The_assembly_has_a_public_key_but_no_strong_name_signature_directory_ ); }

		const MX_DIR & dFix = m_chHeader.dVTableFixups;
		if ( dFix.ui32Rva && dFix.ui32Size ) {
			const uint32_t ui32Count = std::min<uint32_t>( dFix.ui32Size / 8, 4096 );
			std::vector<uint8_t> vFix( size_t( ui32Count ) * 8 );
			if ( ui32Count && ReadRva( dFix.ui32Rva, vFix.data(), uint32_t( vFix.size() ) ) ) {
				for ( uint32_t I = 0; I < ui32Count; ++I ) {
					MX_VTFIXUP vfFix;
					vfFix.ui32Rva = Le32( vFix.data() + I * 8 );
					vfFix.ui16Count = Le16( vFix.data() + I * 8 + 4 );
					vfFix.ui16Type = Le16( vFix.data() + I * 8 + 6 );
					m_vFixups.push_back( vfFix );
				}
			}
		}

		const MX_DIR & dNative = m_chHeader.dManagedNative;
		if ( dNative.ui32Rva && dNative.ui32Size >= 16 ) {
			uint8_t ui8R2R[16] = {};
			if ( ReadRva( dNative.ui32Rva, ui8R2R, 16 ) && Le32( ui8R2R ) == 0x00525452 ) {
				m_bR2R = true;
				m_ui16R2RMajor = Le16( ui8R2R + 4 );
				m_ui16R2RMinor = Le16( ui8R2R + 6 );
				m_ui32R2RFlags = Le32( ui8R2R + 8 );
				m_ui32R2RSections = Le32( ui8R2R + 12 );
			}
		}

		if ( !(m_chHeader.ui32Flags & MX_CF_ILONLY) ) { AddFinding( MX_S_INFO, _DEC_WS_130959AF_The_image_is_not_IL_only__it_contains_native_code__mixed_mode_C___CLI_or_ReadyToRun__or_exports_through_v_table_fix_ups_ ); }
		if ( m_chHeader.ui32Flags & MX_CF_NATIVE_ENTRYPOINT ) { AddFinding( MX_S_INFO, _DEC_WS_10127A8A_The_entry_point_is_native_code_at_RVA_ + Hex( m_chHeader.ui32EntryPoint, 8 ) + _DEC_WS_0ED4E242__ ); }
		else if ( m_chHeader.ui32EntryPoint ) {
			const uint8_t ui8T = uint8_t( m_chHeader.ui32EntryPoint >> 24 );
			const uint32_t ui32R = m_chHeader.ui32EntryPoint & 0xFFFFFF;
			if ( m_bTables && ((ui8T != MX_T_METHODDEF && ui8T != MX_T_FILE) || !ui32R || ui32R > Rows( ui8T )) ) { AddFinding( MX_S_WARNING, _DEC_WS_879E093E_The_entry_point_token_ + Hex( m_chHeader.ui32EntryPoint, 8 ) + _DEC_WS_D664559B__does_not_name_a_method_or_file_ ); }
		}
		if ( m_bR2R ) { AddFinding( MX_S_INFO, _DEC_WS_0D776622_The_assembly_contains_ReadyToRun__precompiled__native_code_ ); }
		if ( m_vFixups.size() ) { AddFinding( MX_S_INFO, Dec( m_vFixups.size() ) + _DEC_WS_8D68486A__v_table_fix_up_entries_let_native_code_call_managed_methods__C___CLI_or_unmanaged_exports__ ); }
	}

	/**
	 * Adds a finding.
	 *
	 * \param _ui8Severity The severity.
	 * \param _wsText The description.
	 **/
	void CPeDotNet::AddFinding( uint8_t _ui8Severity, const std::wstring &_wsText ) {
		if ( m_vFindings.size() >= 256 ) { return; }
		MX_FINDING fFind;
		fFind.ui8Severity = _ui8Severity;
		fFind.wsText = _wsText;
		m_vFindings.push_back( fFind );
	}

}	// namespace mx
