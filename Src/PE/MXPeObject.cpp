#include "MXPeObject.h"

#include "../CRC/MXCrc.h"
#include "../Utilities/MXHashes.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cmath>

namespace mx {

	CPeObject::CPeObject() :
		m_piedExportDesc( nullptr ),
		m_pirdResourceDir( nullptr ),
		m_uiImageBase( 0 ),
		m_uiDosHeaderOffset( 0 ),
		m_uiDosStubOffset( 0 ),
		m_uiCoffHeaderOffset( 0 ),
		m_uiWinOptHeaderOffset( 0 ),
		m_uiWin6432HeaderOffset( 0 ),
		m_uiDataDirsOffset( 0 ),
		m_uiSectionsOffset( 0 ),
		m_uiExportOffset( 0 ),
		m_uiImportOffset( 0 ),
		m_uiResourceOffset( 0 ),
		m_uiRelocOffset( 0 ) {
		::ZeroMemory( &m_dhDosHeader, sizeof( m_dhDosHeader ) );
		::ZeroMemory( &m_chHeader, sizeof( m_chHeader ) );
		::ZeroMemory( &m_woWinOpt, sizeof( m_woWinOpt ) );
		::ZeroMemory( &m_cwpWin32, sizeof( m_cwpWin32 ) );
		::ZeroMemory( &m_cwpWin64, sizeof( m_cwpWin64 ) );
	}
	CPeObject::~CPeObject() {
	}

	// == Functions.
	BOOL CPeObject::LoadImageFromFile( const wchar_t * _pwcPath ) {
		m_wsPath = _pwcPath;
		CFile fFile;
		if ( !fFile.OpenFile( _pwcPath, TRUE ) ) { return FALSE; }
		return LoadImageFromMemory( fFile );
	}

	BOOL CPeObject::LoadImageFromMemory( CFile &_fFile ) {
		try {
			return LoadImage( _fFile );
		}
		catch ( ... ) { return FALSE; }
	}

	/**
	 * Loads the image from an opened file.
	 *
	 * \param _fFile The file, with its pointer at the start of the image.
	 * \return Returns TRUE if the file is a PE file that could be loaded.
	 **/
	BOOL CPeObject::LoadImage( CFile &_fFile ) {
		m_ui64FileSize = _fFile.Size();
		m_uiDosHeaderOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		if ( _fFile.Read( &m_dhDosHeader, sizeof( m_dhDosHeader ) ) != sizeof( m_dhDosHeader ) ) { return FALSE; }
		if ( m_dhDosHeader.Signature != 0x5A4D ) { return FALSE; }
		if ( m_dhDosHeader.PeOffset <= sizeof( m_dhDosHeader ) ) { return FALSE; }
		

		// Actual DOS block.
		m_vDosStub.resize( m_dhDosHeader.PeOffset - sizeof( m_dhDosHeader ) );
		if ( !m_vDosStub.size() ) { return FALSE; }
		m_uiDosStubOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		if ( _fFile.Read( &m_vDosStub[0], m_vDosStub.size() ) != m_vDosStub.size() ) { return FALSE; }

		// PE header.
		m_uiCoffHeaderOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		if ( _fFile.Read( &m_chHeader, sizeof( m_chHeader ) ) != sizeof( m_chHeader ) ) { return FALSE; }
		if ( (*reinterpret_cast<uint32_t *>(m_chHeader.PeSignature)) != 0x00004550 ) { return FALSE; }

		// Optional header.
		m_uiWinOptHeaderOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		if ( _fFile.Read( &m_woWinOpt, sizeof( m_woWinOpt ) ) != sizeof( m_woWinOpt ) ) { return FALSE; }

		uint32_t uiDatDirSize = 0;
		if ( m_woWinOpt.Magic == MX_IMAGE_NT_OPTIONAL_HDR32_MAGIC ) {
			m_uiWin6432HeaderOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
			if ( _fFile.Read( &m_cwpWin32, sizeof( m_cwpWin32 ) ) != sizeof( m_cwpWin32 ) ) { return FALSE; }
			uiDatDirSize = m_cwpWin32.NumberOfRvaAndSizes;
			m_uiImageBase = m_cwpWin32.ImageBase;
		}
		else if ( m_woWinOpt.Magic == MX_IMAGE_NT_OPTIONAL_HDR64_MAGIC ) {
			m_uiWin6432HeaderOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
			if ( _fFile.Read( &m_cwpWin64, sizeof( m_cwpWin64 ) ) != sizeof( m_cwpWin64 ) ) { return FALSE; }
			uiDatDirSize = m_cwpWin64.NumberOfRvaAndSizes;
			m_uiImageBase = m_cwpWin64.ImageBase;
		}
		else {
			return FALSE;
		}

		if ( uiDatDirSize > MX_IMAGE_NUMBEROF_DIRECTORY_ENTRIES ) {
			return FALSE;
		}

		m_vDataDirectories.resize( uiDatDirSize );
		m_uiDataDirsOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		for ( uint32_t I = 0; I < uiDatDirSize; ++I ) {
			if ( _fFile.Read( &m_vDataDirectories[I], sizeof( MX_DATA_DIRECTORY ) ) != sizeof( MX_DATA_DIRECTORY ) ) { return FALSE; }
		}
		
		m_vSections.resize( CoffHeader().NumberOfSections );
		m_uiSectionsOffset = static_cast<uint32_t>(_fFile.MovePointerBy( 0 ));
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			if ( _fFile.Read( &m_vSections[I], sizeof( MX_IMAGE_SECTION_HEADER ) ) != sizeof( MX_IMAGE_SECTION_HEADER ) ) { return FALSE; }
			if ( !m_vSections[I].SizeOfRawData ) {
				//return FALSE;	// Necessary?
			}
		}
		uint64_t ui64Pointer = _fFile.MovePointerBy( 0 );

		m_vSectionData.resize( CoffHeader().NumberOfSections );
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			m_vSectionData[I].ui64FileOffset = m_vSections[I].PointerToRawData;
			m_vSectionData[I].ui64RelocAddress = m_vSections[I].VirtualAddress;
			if ( m_vSections[I].SizeOfRawData && m_vSections[I].PointerToRawData < m_ui64FileSize ) {
				const uint32_t ui32Size = uint32_t( std::min<uint64_t>( m_vSections[I].SizeOfRawData, m_ui64FileSize - m_vSections[I].PointerToRawData ) );
				if ( !_fFile.MovePointerTo( m_vSections[I].PointerToRawData ) ) { return FALSE; }
				m_vSectionData[I].vData.resize( ui32Size );
				if ( _fFile.Read( &m_vSectionData[I].vData[0], ui32Size ) != ui32Size ) { return FALSE; }
			}
		}

		m_piedExportDesc = nullptr;
		m_uiExportOffset = 0;
		if ( HasExportDesc() ) {
			uint32_t uiOffset;
			uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress, uiOffset );
			if ( uiIndex == MX_ERROR ) { return FALSE; }
			// Add until we get a fully 0'ed MX_IMAGE_EXPORT_DIRECTORY.
			// Can't read past the chunk.
			if ( uiOffset + sizeof( MX_IMAGE_EXPORT_DIRECTORY ) > m_vSectionData[uiIndex].vData.size() ) { return FALSE; }
			// Just point into the chunk.
			m_piedExportDesc = reinterpret_cast<MX_IMAGE_EXPORT_DIRECTORY *>(&m_vSectionData[uiIndex].vData[uiOffset]);
			m_uiExportOffset = static_cast<uint32_t>(m_vSectionData[uiIndex].ui64FileOffset + uiOffset);
		}

		// Import table.
		m_uiImportOffset = 0;
		if ( HasImportDesc() ) {
			/*auto sSizeOf = sizeof( MX_IMAGE_IMPORT_DESCRIPTOR );
			auto sSize = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].Size % sizeof( MX_IMAGE_IMPORT_DESCRIPTOR );
			if ( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].Size % sizeof( MX_IMAGE_IMPORT_DESCRIPTOR ) != 0 ) {
				return FALSE;
			}*/
			uint32_t uiMax = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].Size / sizeof( MX_IMAGE_IMPORT_DESCRIPTOR );
			uint32_t uiOffset;
			uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress, uiOffset );
			if ( uiIndex == MX_ERROR ) { return FALSE; }
			// Add until we get a fully 0'ed MX_IMAGE_IMPORT_DESCRIPTOR.
			do {
				// Can't read past the chunk.
				if ( uiOffset + sizeof( MX_IMAGE_IMPORT_DESCRIPTOR ) > m_vSectionData[uiIndex].vData.size() ) { return FALSE; }
				// Just point into the chunk.
				MX_IMAGE_IMPORT_DESCRIPTOR * piidTemp = reinterpret_cast<MX_IMAGE_IMPORT_DESCRIPTOR *>(&m_vSectionData[uiIndex].vData[uiOffset]);
				if ( !m_uiImportOffset ) {
					m_uiImportOffset = static_cast<uint32_t>(m_vSectionData[uiIndex].ui64FileOffset + uiOffset);
				}
				m_vImportDesc.push_back( piidTemp );
				// Check for all being NULL.
				if ( piidTemp->Characteristics == 0 &&
					piidTemp->FirstThunk == 0 &&
					piidTemp->ForwarderChain == 0 &&
					piidTemp->Name == 0 &&
					piidTemp->TimeDateStamp == 0 ) { break; }
				uiOffset += sizeof( MX_IMAGE_IMPORT_DESCRIPTOR );
			} while ( TRUE );
			if ( m_vImportDesc.size() > uiMax ) { return FALSE; }
		}
		
		// Resources.
		if ( HasResourceDesc() ) {
			uint32_t uiOffset;
			uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress, uiOffset );
			if ( uiIndex == MX_ERROR ) { return FALSE; }
			// Add until we get a fully 0'ed MX_IMAGE_DIRECTORY_ENTRY_RESOURCE.
			// Can't read past the chunk.
			if ( uiOffset + sizeof( MX_IMAGE_RESOURCE_DIRECTORY ) > m_vSectionData[uiIndex].vData.size() ) { return FALSE; }
			// Just point into the chunk.
			m_pirdResourceDir = reinterpret_cast<MX_IMAGE_RESOURCE_DIRECTORY *>(&m_vSectionData[uiIndex].vData[uiOffset]);
/*			std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> vTemp;
			MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * pirdeEntry = reinterpret_cast<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY *>(&m_vSectionData[uiIndex].vData[uiOffset+sizeof( MX_IMAGE_RESOURCE_DIRECTORY )]);
			for ( uint32_t I = 0; I < m_pirdResourceDir->NumberOfIdEntries + m_pirdResourceDir->NumberOfNamedEntries; ++I ) {
				vTemp.push_back( pirdeEntry[I] );
			}
			*/
			m_uiResourceOffset = static_cast<uint32_t>(m_vSectionData[uiIndex].ui64FileOffset + uiOffset);
		}
		
		// Relocations.
		// m_uiRelocOffset
		if ( HasRelocDesc() ) {
			uint32_t uiOffset;
			uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].VirtualAddress, uiOffset );
			if ( uiIndex == MX_ERROR ) { return FALSE; }
			
			m_uiRelocOffset = static_cast<uint32_t>(m_vSectionData[uiIndex].ui64FileOffset + uiOffset);
			const uint64_t ui64RelocEnd = std::min<uint64_t>( uint64_t( uiOffset ) + m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BASERELOC].Size, m_vSectionData[uiIndex].vData.size() );
			while ( uint64_t( uiOffset ) + sizeof( MX_IMAGE_BASE_RELOCATION ) <= ui64RelocEnd ) {
				MX_BASE_RELOC brReloc;
				brReloc.ui64FileOffset = m_vSectionData[uiIndex].ui64FileOffset + uiOffset;
				
				brReloc.pibrReloc = reinterpret_cast<MX_IMAGE_BASE_RELOCATION *>(&m_vSectionData[uiIndex].vData[uiOffset]);
				if ( brReloc.pibrReloc->SizeOfBlock < sizeof( MX_IMAGE_BASE_RELOCATION ) || uint64_t( uiOffset ) + brReloc.pibrReloc->SizeOfBlock > ui64RelocEnd ) { break; }
				brReloc.uiTotal = (brReloc.pibrReloc->SizeOfBlock - sizeof( MX_IMAGE_BASE_RELOCATION )) / sizeof( uint16_t );
				brReloc.puiOffsets = reinterpret_cast<uint16_t *>(reinterpret_cast<uint8_t *>(brReloc.pibrReloc) + sizeof( MX_IMAGE_BASE_RELOCATION ));
	
				m_vBaseRelocations.push_back( brReloc );

				uiOffset += sizeof( MX_IMAGE_BASE_RELOCATION ) + (sizeof( uint16_t ) * brReloc.uiTotal);
			}
		}

		m_vSectionEntropy.assign( m_vSectionData.size(), 0.0 );
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			uint64_t ui64Counts[256] = {};
			for ( auto aByte : m_vSectionData[I].vData ) { ++ui64Counts[aByte]; }
			m_vSectionEntropy[I] = Entropy( ui64Counts, m_vSectionData[I].vData.size() );
		}

		m_ui64EndOfImageData = std::min<uint64_t>( SizeOfHeaders(), m_ui64FileSize );
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			if ( m_vSections[I].SizeOfRawData ) {
				m_ui64EndOfImageData = std::max<uint64_t>( m_ui64EndOfImageData, uint64_t( m_vSections[I].PointerToRawData ) + m_vSections[I].SizeOfRawData );
			}
		}
		m_ui64EndOfImageData = std::min( m_ui64EndOfImageData, m_ui64FileSize );
		if ( m_ui64FileSize > m_ui64EndOfImageData ) {
			m_ui64OverlayOffset = m_ui64EndOfImageData;
			m_ui64OverlaySize = m_ui64FileSize - m_ui64EndOfImageData;
		}

		DecodeRichHeader();
		ReadCoffStrings( _fFile );
		DecodeExtraDirectories( _fFile );
		DecodeImports( _fFile );
		DecodeExports( _fFile );
		m_bFileStats = m_bComputeFileStats ? ComputeFileStats( _fFile ) : false;
		Validate();
		return TRUE;
	}

	uint64_t CPeObject::FileOffsetToRelocAddress( uint64_t _uiFileAddr ) const {
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			uint64_t uiEnd = m_vSectionData[I].ui64FileOffset + m_vSectionData[I].vData.size();
			if ( _uiFileAddr >= m_vSectionData[I].ui64FileOffset && _uiFileAddr < uiEnd ) {
				return _uiFileAddr - m_vSectionData[I].ui64FileOffset + m_vSectionData[I].ui64RelocAddress;
			}
		}
		// Probably below the relocation sections.
		return _uiFileAddr;
	}

	uint64_t CPeObject::RelocAddressToFileOffset( uint64_t _uiRelocAddr ) const {
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			uint64_t uiEnd = m_vSectionData[I].ui64RelocAddress + m_vSectionData[I].vData.size();
			if ( _uiRelocAddr >= m_vSectionData[I].ui64RelocAddress && _uiRelocAddr < uiEnd ) {
				return _uiRelocAddr - m_vSectionData[I].ui64RelocAddress + m_vSectionData[I].ui64FileOffset;
			}
		}
		return _uiRelocAddr;
	}

	uint64_t CPeObject::NameOfSectionByRelocAddress( uint64_t _uiRelocAddr, std::string &_sReturn ) const {
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			uint64_t uiEnd = m_vSectionData[I].ui64RelocAddress + m_vSectionData[I].vData.size();
			if ( _uiRelocAddr >= m_vSectionData[I].ui64RelocAddress && _uiRelocAddr < uiEnd ) {
				for ( size_t J = 0; J < sizeof( Sections()[I].Name ); ++J ) {
					if ( !Sections()[I].Name[J] ) { return _uiRelocAddr - m_vSectionData[I].ui64RelocAddress; }
					_sReturn.push_back( Sections()[I].Name[J] );
				}
				return _uiRelocAddr - m_vSectionData[I].ui64RelocAddress;
			}
		}
		return 0;
	}

	VOID CPeObject::ImportDllNameByIndex( uint32_t _ui32Index, std::string &_sReturn ) const {
		if ( _ui32Index >= m_vImportDesc.size() ) { return; }
		uint32_t ui32Name = m_vImportDesc[_ui32Index]->Name;
		uint32_t uiOffset;
		uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( ui32Name, uiOffset );
		if ( uiIndex != MX_ERROR ) {
			while ( uiOffset < SectionData()[uiIndex].vData.size() ) {
				CHAR cTemp = SectionData()[uiIndex].vData[uiOffset++];
				if ( !cTemp ) { break; }
				_sReturn.push_back( cTemp );
			}
		}
	}

	VOID CPeObject::GetExportDllName( std::string &_sReturn ) const {
		if ( HasExportDesc() && ExportDescriptor() ) {
			GetString( ExportDescriptor()->Name, _sReturn );
		}
	}

	VOID CPeObject::GetString( uint64_t _uiRelocAddr, std::string &_sReturn ) const {
		CHAR cChar;
		do {
			if ( ReadRelocBytes( _uiRelocAddr++, &cChar, sizeof( cChar ) ) != sizeof( cChar ) ) { return; }
			if ( !cChar ) { return; }
			_sReturn.push_back( cChar );
		} while ( cChar );
	}

	VOID CPeObject::GetSizedWideString( uint64_t _uiRelocAddr, std::string &_sReturn ) const {
		WCHAR wChar;
		uint16_t uiLen;
		std::wstring wTemp;
		if ( ReadRelocBytes( _uiRelocAddr, &uiLen, sizeof( uiLen ) ) != sizeof( uiLen ) ) { return; }
		_uiRelocAddr += sizeof( uiLen );

		for ( uint16_t I = 0; I < uiLen; ++I ) {
			if ( ReadRelocBytes( _uiRelocAddr, &wChar, sizeof( wChar ) ) != sizeof( wChar ) ) { return; }
			//if ( !wChar ) { return; }
			wTemp.push_back( wChar );
			_uiRelocAddr += sizeof( wChar );
		}
		_sReturn += ee::CExpEval::WStringToString( wTemp );
	}

	uint64_t CPeObject::ReadRelocBytes( uint64_t _uiAddr, VOID * _pvDst, uint64_t _uiTotal ) const {
		uint32_t uiOffset;
		uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( _uiAddr, uiOffset );
		if ( uiIndex == MX_ERROR ) { return 0; }
		uint64_t uiEnd = m_vSectionData[uiIndex].ui64RelocAddress + m_vSectionData[uiIndex].vData.size();
		uint64_t uiReadEnd = _uiAddr + _uiTotal;
		uiReadEnd = std::min( uiReadEnd, uiEnd );
		_uiTotal = uiReadEnd - _uiAddr;
		std::memcpy( _pvDst, &m_vSectionData[uiIndex].vData[uiOffset], _uiTotal );
		return _uiTotal;
	}

	uint32_t CPeObject::RelocAddrToRelocIndexAndOffset( uint64_t _uiAddr, uint32_t &_uiOffset ) const {
		for ( size_t I = 0; I < m_vSectionData.size(); ++I ) {
			uint64_t uiEnd = m_vSectionData[I].ui64RelocAddress + m_vSectionData[I].vData.size();
			if ( _uiAddr >= m_vSectionData[I].ui64RelocAddress && _uiAddr < uiEnd ) {
				_uiOffset = _uiAddr - m_vSectionData[I].ui64RelocAddress;
				return I;
			}
		}
		return MX_ERROR;
	}

	VOID CPeObject::GetExports( std::vector<CPeObject::MX_EXPORT> &_vReturn ) const {
		if ( HasExportDesc() && ExportDescriptor() ) {
			uint32_t uiTotal = std::max( ExportDescriptor()->NumberOfFunctions, ExportDescriptor()->NumberOfNames );
			_vReturn.reserve( uiTotal );
			uint32_t uiFuncArray, uiNameArray, uiOrdinArray;
			for ( uint32_t I = 0; I < uiTotal; ++I ) {
				MX_EXPORT eExport;
				eExport.uiAddress = 0;
				eExport.uiOrdinal = 0;
				eExport.ui64FileOffsetAddr = RelocAddressToFileOffset( ExportDescriptor()->AddressOfFunctions + I * 4 );
				eExport.ui64FileOffsetEat = eExport.ui64FileOffsetAddr;
				eExport.ui64FileOffsetName = 0;
				eExport.ui64FileOffsetOrd = RelocAddressToFileOffset( ExportDescriptor()->AddressOfNameOrdinals + I * 2 );

				uint16_t ui16AddressIndex = 0;
				if ( I < ExportDescriptor()->NumberOfNames ) {
					if ( ReadRelocBytes( ExportDescriptor()->AddressOfNames + I * 4, &uiNameArray, sizeof( uiNameArray ) ) != sizeof( uiNameArray ) ) { return; }
					GetString( uiNameArray, eExport.sName );
					eExport.ui64FileOffsetName = RelocAddressToFileOffset( uiNameArray );

					if ( ReadRelocBytes( ExportDescriptor()->AddressOfNameOrdinals + I * 2, &eExport.uiOrdinal, sizeof( eExport.uiOrdinal ) ) != sizeof( eExport.uiOrdinal ) ) { return; }
					ui16AddressIndex = eExport.uiOrdinal;
					eExport.uiOrdinal += ExportDescriptor()->Base;
				}
				else {
					GetExportDllName( eExport.sName );
					eExport.sName.push_back( '.' );
					ui16AddressIndex = I;
					eExport.uiOrdinal = I + ExportDescriptor()->Base;
					CUtilities::ToUnsigned( eExport.uiOrdinal, eExport.sName );
				}

				if ( ui16AddressIndex < ExportDescriptor()->NumberOfFunctions ) {
					eExport.ui64FileOffsetEat = RelocAddressToFileOffset( ExportDescriptor()->AddressOfFunctions + ui16AddressIndex * 4 );
					if ( ReadRelocBytes( ExportDescriptor()->AddressOfFunctions + ui16AddressIndex * 4, &eExport.uiAddress, sizeof( uint32_t ) ) != sizeof( uint32_t ) ) { return; }
					eExport.uiAddress += ImageBase();
				}
				_vReturn.push_back( eExport );
			}
		}
	}

	VOID CPeObject::GetImportsFromImportDescByIndex( uint32_t _ui32Index, std::vector<CPeObject::MX_IMPORT> &_vReturn ) const {
#define MX_READ( ADDR, RET )	if ( ReadRelocBytes( ADDR, &RET, sizeof( RET ) ) != sizeof( RET ) ) { return; }
		const uint32_t ui32ReadSize = Is64() ? sizeof( uint64_t ) : sizeof( uint32_t );
		if ( _ui32Index < m_vImportDesc.size() ) {
			uint32_t uiTable = m_vImportDesc[_ui32Index]->FirstThunk;
			uint64_t uiPointer = 1;
			while ( uiPointer ) {
				uiPointer = 0;
				if ( ReadRelocBytes( uiTable, &uiPointer, ui32ReadSize ) == ui32ReadSize ) {
					CPeObject::MX_IMPORT iImport;
					BOOL bInFile = RelocAddressIsInFile( uiPointer );
					if ( bInFile ) {
						iImport.ui64FileOffset = RelocAddressToFileOffset( uiPointer );
						// Read the oridinal.
						MX_READ( uiPointer, iImport.uiOrdinal );
						uiPointer += sizeof( iImport.uiOrdinal );
						CHAR cTemp;
						MX_READ( uiPointer++, cTemp );
						while ( cTemp ) {
							iImport.sName.push_back( cTemp );
							MX_READ( uiPointer++, cTemp );
						}
						iImport.bBound = FALSE;
						if ( iImport.uiOrdinal == 0 && iImport.sName.size() == 0 ) { return; }
						_vReturn.push_back( iImport );
					}
					else {
						if ( !uiPointer ) { return; }
						// A bound address (address is hardcoded to be the address where a DLL will be loaded and have the desired function).
						iImport.ui64FileOffset = RelocAddressToFileOffset( uiTable );

						if ( m_vImportDesc[_ui32Index]->TimeDateStamp == 0 ) {
							iImport.uiOrdinal = uiPointer & 0xFFFF;
							ImportDllNameByIndex( _ui32Index, iImport.sName );
							iImport.sName.push_back( '.' );
							CUtilities::ToUnsigned( iImport.uiOrdinal, iImport.sName );
							iImport.bBound = TRUE;	// Tells it how to print the raw bytes.
						}
						else {
							CHAR szBuffer[32];
							iImport.uiOrdinal = 0;
							std::sprintf( szBuffer, "<%s>", CUtilities::ToHex( uiPointer, Is64() ? 16 : 8 ) );
							iImport.sName = szBuffer;
							iImport.bBound = TRUE;
						}
						_vReturn.push_back( iImport );
					}
				}
				else { return; }
				uiTable += ui32ReadSize;
			}
		}
#undef MX_READ
	}

	// Returns the address without modification or 0.
	uint64_t CPeObject::GetExportAddress( const char * _pcExport ) const {
		if ( HasExportDesc() && ExportDescriptor() ) {
			CSecureString sExport = _pcExport;
			uint32_t uiTotal = ExportDescriptor()->NumberOfNames;
			uint32_t uiNameArray;
			for ( uint32_t I = 0; I < uiTotal; ++I ) {
				if ( ReadRelocBytes( ExportDescriptor()->AddressOfNames + I * 4, &uiNameArray, sizeof( uiNameArray ) ) != sizeof( uiNameArray ) ) { return 0; }
				CSecureString sName;
				GetString( uiNameArray, sName );
				if ( sName == sExport ) {
					uint16_t ui16AddressIndex = 0;
					if ( ReadRelocBytes( ExportDescriptor()->AddressOfNameOrdinals + I * 2, &ui16AddressIndex, sizeof( ui16AddressIndex ) ) != sizeof( ui16AddressIndex ) ) { return 0; }
					if ( ui16AddressIndex < ExportDescriptor()->NumberOfFunctions ) {
						uint32_t uiAddress;
						if ( ReadRelocBytes( ExportDescriptor()->AddressOfFunctions + ui16AddressIndex * 4, &uiAddress, sizeof( uiAddress ) ) != sizeof( uiAddress ) ) { return 0; }
						return uiAddress;
					}
					// Address not found associated with it.
					return 0;
				}
			}
		}
		return 0;
	}

	VOID CPeObject::RelocAddressToStringwithSection( uint64_t _uiRelocAddr, std::string &_sReturn ) const {
		CHAR szBuffer[128];
		if ( !_uiRelocAddr ) {
			CUtilities::ToHex( _uiRelocAddr, szBuffer, std::size( szBuffer ), 8 );
		}
		else {
			CHAR szTemp[32];
			std::sprintf( szBuffer, "%s (%s after loading)",
				CUtilities::ToHex( _uiRelocAddr, 8 ),
				CUtilities::ToHex( _uiRelocAddr + ImageBase(), szTemp, std::size( szTemp ), 0 ) );
		}
		_sReturn += szBuffer;
		if ( _uiRelocAddr ) {
			std::string sTemp;
			uint64_t uiOffset = NameOfSectionByRelocAddress( _uiRelocAddr, sTemp );
			if ( sTemp.size() ) {
				CHAR szTemp[32];
				std::sprintf( szTemp, " ([\"%s\"+%s])", sTemp.c_str(), CUtilities::ToHex( uiOffset, 0 ) );

				_sReturn += szTemp;
			}
		}
	}

	// _uiAddr is given as a RAM address, and this determines if the given address falls within the memory this file would use if properly loaded to memory and expanded starting from its image base.
	BOOL CPeObject::AddressIsInLoadedFile( uint64_t _uiAddr ) const {
		if ( _uiAddr < ImageBase() ) { return FALSE; }
		uint64_t uiEndAddress = ImageBase();
		for ( size_t I = 0; I < SectionData().size(); ++I ) {
			uiEndAddress = std::max( uiEndAddress, SectionData()[I].ui64RelocAddress + SectionData()[I].vData.size() + ImageBase() );
		}
		return _uiAddr < uiEndAddress;
	}

	// _uiAddr is a file offset.
	BOOL CPeObject::RelocAddressIsInFile( uint64_t _uiAddr ) const {
		uint64_t uiEndAddress = 0;
		for ( size_t I = 0; I < SectionData().size(); ++I ) {
			uiEndAddress = std::max( uiEndAddress, SectionData()[I].ui64RelocAddress + SectionData()[I].vData.size() + ImageBase() );
		}
		return _uiAddr < uiEndAddress;
	}

	// Fills a vector with a resource.
	bool CPeObject::GetResource( const MX_IMAGE_RESOURCE_DATA_ENTRY * _irdeResource, std::vector<uint8_t> &_vResult ) const {
		// Try/catch in case the pointer points outside our loaded memory or is otherwise corrupt.
		try {
			_vResult.resize( _irdeResource->Size );
			if ( _irdeResource->Size ) {
				return ReadRelocBytes( _irdeResource->OffsetToData, &_vResult[0], _irdeResource->Size ) == _irdeResource->Size;
			}
		}
		catch ( const std::bad_alloc /*& _eE*/ ) {}
		return false;
	}

	// Gathers all resources.
	bool CPeObject::GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult ) const {
		_vResult.clear();
		if ( HasResourceDesc() && ResourceDescriptor() ) {
			std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> vResourceDirStack;
			uint32_t uiOffset;
			uint32_t uiIndex = RelocAddrToRelocIndexAndOffset( DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_RESOURCE].VirtualAddress, uiOffset );
			try {
				return GetAllResources( _vResult, ResourceDescriptor(), uiIndex, vResourceDirStack );
			}
			catch ( const std::bad_alloc /*& _eE*/ ) { return false; }
		}
		return true;
	}

	// Recursively advances down a directory while gathering resources.
	bool CPeObject::GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult,
		const MX_IMAGE_RESOURCE_DIRECTORY * _pirdDesc, uint32_t _uiSectionIndex,
		std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> &_vDirStack ) const {
		if ( _vDirStack.size() >= 16 || _vResult.size() >= 0x10000 ) { return true; }
		uint32_t uiTotal = _pirdDesc->NumberOfNamedEntries + _pirdDesc->NumberOfIdEntries;
		
		const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * pirdeEntry = reinterpret_cast<const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY *>(_pirdDesc + 1);
		
		size_t sEndAddr = reinterpret_cast<size_t>(&SectionData()[_uiSectionIndex].vData[0]) + SectionData()[_uiSectionIndex].vData.size();
		for ( uint32_t I = 0; I < uiTotal; ++I, ++pirdeEntry ) {
			// Check bounds.
			if ( reinterpret_cast<size_t>(pirdeEntry + 1) > sEndAddr ) {
				// Trying to read past the section.  No way to continue.
				break;
			}
			_vDirStack.push_back( (*pirdeEntry) );
			if ( !GetAllResources( _vResult,
				pirdeEntry, _uiSectionIndex,
				_vDirStack ) ) { return false; }
			_vDirStack.pop_back();
		}
		
		return true;
	}

	// Recursively advances down a directory while gathering resources.
	bool CPeObject::GetAllResources( std::vector<MX_EXTRACTED_RESOURCE> &_vResult,
		const MX_IMAGE_RESOURCE_DIRECTORY_ENTRY * _pirdeEntry, uint32_t _uiSectionIndex,
		std::vector<MX_IMAGE_RESOURCE_DIRECTORY_ENTRY> &_vDirStack ) const {

		uint64_t uiOffset = reinterpret_cast<size_t>(_pirdeEntry) - reinterpret_cast<size_t>(&SectionData()[_uiSectionIndex].vData[0]);
		uiOffset += SectionData()[_uiSectionIndex].ui64FileOffset;

		if ( (_pirdeEntry->Data & 0x80000000) ) {
			// Points to an MX_IMAGE_RESOURCE_DIRECTORY.
			size_t sOffset = _pirdeEntry->Data & 0x7FFFFFFF;
			if ( sOffset + sizeof( MX_IMAGE_RESOURCE_DIRECTORY ) <= SectionData()[_uiSectionIndex].vData.size() ) {
				const MX_IMAGE_RESOURCE_DIRECTORY * pirdResDir = reinterpret_cast<const MX_IMAGE_RESOURCE_DIRECTORY *>(&SectionData()[_uiSectionIndex].vData[sOffset]);
				//AddResourceDesc( ptviTemp, (*pirdResDir), _poPeObject, sOffset + _poPeObject.SectionData()[_uiSectionIndex].ui64FileOffset );
				return GetAllResources( _vResult, pirdResDir, _uiSectionIndex, _vDirStack );
			}
		}
		else {
			size_t sOffset = _pirdeEntry->Data;
			if ( sOffset + sizeof( MX_IMAGE_RESOURCE_DATA_ENTRY ) <= SectionData()[_uiSectionIndex].vData.size() ) {
				const MX_IMAGE_RESOURCE_DATA_ENTRY * pirdResDir = reinterpret_cast<const MX_IMAGE_RESOURCE_DATA_ENTRY *>(&SectionData()[_uiSectionIndex].vData[sOffset]);
				size_t sIdx = _vResult.size();
				_vResult.push_back( MX_EXTRACTED_RESOURCE() );
				if ( sIdx >= _vResult.size() ) { return false; }
				_vResult[sIdx].vDirEntries = _vDirStack;
				_vResult[sIdx].irdeDataEntry = (*pirdResDir);
				return GetResource( &_vResult[sIdx].irdeDataEntry, _vResult[sIdx].vResourceData );
			}
		}
		return false;
	}

	/**
	 * Gets the name of a section.  Long names ("/4" and so on) are looked up in the COFF string table.
	 *
	 * \param _sIdx The index of the section.
	 * \return Returns the name of the section, or an empty string if the index is invalid.
	 **/
	std::string CPeObject::SectionName( size_t _sIdx ) const {
		std::string sRet;
		if ( _sIdx < m_vSections.size() ) {
			for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME; ++I ) {
				if ( !m_vSections[_sIdx].Name[I] ) { break; }
				sRet.push_back( char( m_vSections[_sIdx].Name[I] ) );
			}
			if ( sRet.size() > 1 && sRet[0] == '/' && m_vCoffStrings.size() ) {
				uint64_t ui64Off = 0;
				for ( size_t I = 1; I < sRet.size(); ++I ) {
					if ( sRet[I] < '0' || sRet[I] > '9' ) { return sRet; }
					ui64Off = ui64Off * 10 + uint64_t( sRet[I] - '0' );
				}
				if ( ui64Off >= 4 && ui64Off < m_vCoffStrings.size() ) {
					std::string sLong;
					for ( size_t I = size_t( ui64Off ); I < m_vCoffStrings.size() && m_vCoffStrings[I]; ++I ) { sLong.push_back( m_vCoffStrings[I] ); }
					if ( sLong.size() ) { return sLong; }
				}
			}
		}
		return sRet;
	}

	/**
	 * Reads the COFF string table, which holds long section names.
	 *
	 * \param _fFile The file.
	 **/
	void CPeObject::ReadCoffStrings( CFile &_fFile ) {
		m_vCoffStrings.clear();
		if ( !m_chHeader.PointerToSymbolTable ) { return; }
		const uint64_t ui64Table = uint64_t( m_chHeader.PointerToSymbolTable ) + uint64_t( m_chHeader.NumberOfSymbols ) * 18;
		uint32_t ui32Size = 0;
		if ( !ReadFileAt( _fFile, ui64Table, &ui32Size, sizeof( ui32Size ) ) ) { return; }
		if ( ui32Size <= 4 || ui32Size > 4 * 1024 * 1024 ) { return; }
		try {
			m_vCoffStrings.resize( ui32Size );
			if ( !ReadFileAt( _fFile, ui64Table, m_vCoffStrings.data(), ui32Size ) ) { m_vCoffStrings.clear(); }
		}
		catch ( ... ) { m_vCoffStrings.clear(); }
	}

	/**
	 * Gets the index of the section that contains a relative virtual address.
	 *
	 * \param _ui32Rva The relative virtual address.
	 * \return Returns the index of the section or MX_ERROR.
	 **/
	uint32_t CPeObject::SectionByRva( uint32_t _ui32Rva ) const {
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const uint64_t ui64Size = m_vSections[I].Misc.VirtualSize ? m_vSections[I].Misc.VirtualSize : m_vSections[I].SizeOfRawData;
			if ( _ui32Rva >= m_vSections[I].VirtualAddress && uint64_t( _ui32Rva ) < uint64_t( m_vSections[I].VirtualAddress ) + ui64Size ) {
				return uint32_t( I );
			}
		}
		return MX_ERROR;
	}

	/**
	 * Gets the extended DLL characteristics (from IMAGE_DEBUG_TYPE_EX_DLLCHARACTERISTICS).
	 *
	 * \return Returns the extended DLL characteristics, or 0 if there are none.
	 **/
	uint32_t CPeObject::ExDllCharacteristics() const {
		for ( size_t I = 0; I < m_vDebugInfo.size(); ++I ) {
			if ( m_vDebugInfo[I].iddDir.Type == 20 ) { return m_vDebugInfo[I].ui32ExDllCharacteristics; }
		}
		return 0;
	}

	/**
	 * Gets the number of imported DLLs (not counting the terminating descriptor).
	 *
	 * \return Returns the number of imported DLLs.
	 **/
	uint32_t CPeObject::ImportDllCount() const {
		uint32_t ui32Count = 0;
		for ( size_t I = 0; I < m_vImportDesc.size(); ++I ) {
			const MX_IMAGE_IMPORT_DESCRIPTOR * piidDesc = m_vImportDesc[I];
			if ( piidDesc && (piidDesc->Characteristics || piidDesc->FirstThunk || piidDesc->ForwarderChain || piidDesc->Name || piidDesc->TimeDateStamp) ) {
				++ui32Count;
			}
		}
		return ui32Count;
	}

	/**
	 * Gets the total number of imported functions.
	 *
	 * \return Returns the number of imported functions.
	 **/
	uint64_t CPeObject::ImportFunctionCount() const {
		uint64_t ui64Count = 0;
		for ( auto & aFunc : m_vImportFunctions ) {
			if ( aFunc.sModule < m_vImportModules.size() && !m_vImportModules[aFunc.sModule].bDelay ) { ++ui64Count; }
		}
		return ui64Count;
	}

	/**
	 * Decodes the export directory into m_vExportEntries, m_vExportNames, and m_sExportModuleName.  Failures are not errors.
	 *
	 * \param _fFile The file.
	 **/
	void CPeObject::DecodeExports( CFile &_fFile ) {
		m_vExportEntries.clear();
		m_vExportNames.clear();
		m_sExportModuleName.clear();
		if ( !HasExportDesc() || !ExportDescriptor() ) { return; }
		try {
			const MX_IMAGE_EXPORT_DIRECTORY iedDir = (*ExportDescriptor());
			const uint64_t ui64DirStart = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
			const uint64_t ui64DirEnd = ui64DirStart + m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_EXPORT].Size;
			ReadRvaString( _fFile, iedDir.Name, m_sExportModuleName, 512 );
			const uint32_t ui32Funcs = std::min<uint32_t>( iedDir.NumberOfFunctions, 0x100000 );
			m_vExportEntries.reserve( ui32Funcs );
			for ( uint32_t I = 0; I < ui32Funcs; ++I ) {
				MX_EXPORT_ENTRY eeEntry;
				eeEntry.ui32Index = I;
				uint8_t ui8Bytes[4];
				eeEntry.bRead = ReadRva( _fFile, uint64_t( iedDir.AddressOfFunctions ) + uint64_t( I ) * 4, ui8Bytes, 4 );
				if ( !eeEntry.bRead ) { break; }
				eeEntry.ui32Rva = uint32_t( ui8Bytes[0] ) | (uint32_t( ui8Bytes[1] ) << 8) | (uint32_t( ui8Bytes[2] ) << 16) | (uint32_t( ui8Bytes[3] ) << 24);
				if ( eeEntry.ui32Rva && eeEntry.ui32Rva >= ui64DirStart && eeEntry.ui32Rva < ui64DirEnd ) {
					eeEntry.bForwarder = true;
					ReadRvaString( _fFile, eeEntry.ui32Rva, eeEntry.sForwarder, 1024 );
				}
				m_vExportEntries.push_back( std::move( eeEntry ) );
			}
			const uint32_t ui32Names = std::min<uint32_t>( iedDir.NumberOfNames, 0x100000 );
			m_vExportNames.reserve( ui32Names );
			for ( uint32_t I = 0; I < ui32Names; ++I ) {
				MX_EXPORT_NAME enName;
				enName.ui32NameIndex = I;
				uint8_t ui8Ptr[4], ui8Ord[2];
				if ( !ReadRva( _fFile, uint64_t( iedDir.AddressOfNames ) + uint64_t( I ) * 4, ui8Ptr, 4 ) ) { break; }
				if ( !ReadRva( _fFile, uint64_t( iedDir.AddressOfNameOrdinals ) + uint64_t( I ) * 2, ui8Ord, 2 ) ) { break; }
				enName.ui32NameRva = uint32_t( ui8Ptr[0] ) | (uint32_t( ui8Ptr[1] ) << 8) | (uint32_t( ui8Ptr[2] ) << 16) | (uint32_t( ui8Ptr[3] ) << 24);
				enName.ui16EatIndex = uint16_t( ui8Ord[0] | (uint16_t( ui8Ord[1] ) << 8) );
				enName.bNameRead = ReadRvaString( _fFile, enName.ui32NameRva, enName.sName, 4096 );
				if ( enName.ui16EatIndex < m_vExportEntries.size() ) { m_vExportEntries[enName.ui16EatIndex].vNames.push_back( uint32_t( m_vExportNames.size() ) ); }
				m_vExportNames.push_back( std::move( enName ) );
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Finds an export by name.
	 *
	 * \param _sName The name.
	 * \return Returns the index of the entry in ExportEntries(), or SIZE_MAX.
	 **/
	size_t CPeObject::FindExport( const std::string &_sName ) const {
		for ( auto & aName : m_vExportNames ) {
			if ( aName.bNameRead && aName.sName == _sName && aName.ui16EatIndex < m_vExportEntries.size() ) { return aName.ui16EatIndex; }
		}
		return SIZE_MAX;
	}

	/**
	 * Finds an export by public ordinal.
	 *
	 * \param _ui32Ordinal The public ordinal.
	 * \return Returns the index of the entry in ExportEntries(), or SIZE_MAX if the ordinal is out of range or the slot is unused.
	 **/
	size_t CPeObject::FindExportByOrdinal( uint32_t _ui32Ordinal ) const {
		if ( !ExportDescriptor() || _ui32Ordinal < ExportDescriptor()->Base ) { return SIZE_MAX; }
		const uint64_t ui64Idx = uint64_t( _ui32Ordinal ) - ExportDescriptor()->Base;
		if ( ui64Idx >= m_vExportEntries.size() || !m_vExportEntries[size_t( ui64Idx )].ui32Rva ) { return SIZE_MAX; }
		return size_t( ui64Idx );
	}

	/**
	 * Converts an RVA to a file offset.
	 *
	 * \param _ui64Rva The RVA.
	 * \param _ui64Offset Receives the file offset.
	 * \return Returns true if the RVA is backed by data in the file.
	 **/
	bool CPeObject::RvaToFileOffset( uint64_t _ui64Rva, uint64_t &_ui64Offset ) const {
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = m_vSections[I];
			if ( _ui64Rva >= ishSect.VirtualAddress && _ui64Rva - ishSect.VirtualAddress < ishSect.SizeOfRawData ) {
				const uint64_t ui64Off = uint64_t( ishSect.PointerToRawData ) + (_ui64Rva - ishSect.VirtualAddress);
				if ( ui64Off >= m_ui64FileSize ) { return false; }
				_ui64Offset = ui64Off;
				return true;
			}
		}
		if ( _ui64Rva < SizeOfHeaders() && _ui64Rva < m_ui64FileSize ) {
			_ui64Offset = _ui64Rva;
			return true;
		}
		return false;
	}

	/**
	 * Reads bytes at an RVA from section data or, for addresses in the headers, from the file.
	 *
	 * \param _fFile The file.
	 * \param _ui64Rva The RVA.
	 * \param _pvDst The destination.
	 * \param _ui32Size The number of bytes to read.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeObject::ReadRva( CFile &_fFile, uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const {
		if ( !_ui32Size ) { return true; }
		if ( ReadRelocBytes( _ui64Rva, _pvDst, _ui32Size ) == _ui32Size ) { return true; }
		uint64_t ui64Off;
		if ( _ui64Rva + _ui32Size <= SizeOfHeaders() && RvaToFileOffset( _ui64Rva, ui64Off ) ) { return ReadFileAt( _fFile, ui64Off, _pvDst, _ui32Size ); }
		return false;
	}

	/**
	 * Reads a null-terminated string at an RVA.
	 *
	 * \param _fFile The file.
	 * \param _ui64Rva The RVA.
	 * \param _sResult Receives the string (without the terminator).
	 * \param _sMax The longest string to read.
	 * \return Returns true if a terminator was found within _sMax characters.
	 **/
	bool CPeObject::ReadRvaString( CFile &_fFile, uint64_t _ui64Rva, std::string &_sResult, size_t _sMax ) const {
		_sResult.clear();
		for ( size_t I = 0; I <= _sMax; ++I ) {
			char cChar;
			if ( !ReadRva( _fFile, _ui64Rva + I, &cChar, 1 ) ) { return false; }
			if ( !cChar ) { return true; }
			_sResult.push_back( cChar );
		}
		return false;
	}

	/**
	 * Decodes the import directory, the delay-load import directory, and the bound import directory into m_vImportModules,
	 *	m_vImportFunctions, and m_vBoundImports.  Failures are not errors; whatever cannot be decoded is left out.
	 *
	 * \param _fFile The file.
	 **/
	void CPeObject::DecodeImports( CFile &_fFile ) {
		m_vImportModules.clear();
		m_vImportFunctions.clear();
		m_vBoundImports.clear();
		const uint32_t ui32Width = Is64() ? 8 : 4;
		const uint64_t ui64OrdFlag = Is64() ? 0x8000000000000000ULL : 0x80000000ULL;
		const size_t sMaxFunctions = 0x40000;
		auto fReadThunk = [&]( uint64_t _ui64Rva, uint64_t &_ui64Val ) -> bool {
			_ui64Val = 0;
			uint8_t ui8Bytes[8] = {};
			if ( !ReadRva( _fFile, _ui64Rva, ui8Bytes, ui32Width ) ) { return false; }
			for ( uint32_t I = ui32Width; I-- > 0; ) { _ui64Val = (_ui64Val << 8) | ui8Bytes[I]; }
			return true;
		};
		auto fDecode = [&]( MX_IMPORT_MODULE &_imModule, size_t _sModule, bool _bVaBased ) {
			_imModule.sFirstFunction = m_vImportFunctions.size();
			if ( !_imModule.ui32LookupRva ) { return; }
			const bool bBound = !_imModule.bDelay && !_imModule.ui32OriginalFirstThunk && _imModule.ui32TimeDateStamp;
			uint32_t ui32Count = 0;
			for ( uint32_t I = 0; I < 0x10000; ++I ) {
				if ( m_vImportFunctions.size() >= sMaxFunctions ) {
					_imModule.bTruncated = true;
					break;
				}
				MX_IMPORT_FUNCTION ifFunc;
				ifFunc.sModule = _sModule;
				ifFunc.ui32Index = I;
				ifFunc.ui64LookupRva = uint64_t( _imModule.ui32LookupRva ) + uint64_t( I ) * ui32Width;
				uint64_t ui64Lookup;
				if ( !fReadThunk( ifFunc.ui64LookupRva, ui64Lookup ) ) {
					_imModule.bTruncated = true;
					break;
				}
				if ( !ui64Lookup ) {
					_imModule.bLookupTerminated = true;
					break;
				}
				ifFunc.ui64LookupValue = ui64Lookup;
				if ( _imModule.ui32AddressRva ) {
					ifFunc.ui64AddressRva = uint64_t( _imModule.ui32AddressRva ) + uint64_t( I ) * ui32Width;
					ifFunc.bAddressRead = fReadThunk( ifFunc.ui64AddressRva, ifFunc.ui64AddressValue );
				}
				if ( bBound ) { ifFunc.bBoundOnly = true; }
				else if ( ui64Lookup & ui64OrdFlag ) {
					ifFunc.bByOrdinal = true;
					ifFunc.ui16Ordinal = uint16_t( ui64Lookup & 0xFFFF );
				}
				else {
					uint64_t ui64HintName = ui64Lookup & 0x7FFFFFFFULL;
					if ( _bVaBased && ui64Lookup >= ImageBase() ) { ui64HintName = ui64Lookup - ImageBase(); }
					uint8_t ui8Hint[2];
					std::string sName;
					if ( ReadRva( _fFile, ui64HintName, ui8Hint, 2 ) && ReadRvaString( _fFile, ui64HintName + 2, sName, 1024 ) ) {
						ifFunc.ui64HintNameRva = ui64HintName;
						ifFunc.ui16Hint = uint16_t( ui8Hint[0] | (uint16_t( ui8Hint[1] ) << 8) );
						ifFunc.sName = sName;
						ifFunc.vHintName.reserve( sName.size() + 3 );
						ifFunc.vHintName.push_back( ui8Hint[0] );
						ifFunc.vHintName.push_back( ui8Hint[1] );
						ifFunc.vHintName.insert( ifFunc.vHintName.end(), sName.begin(), sName.end() );
						ifFunc.vHintName.push_back( 0 );
					}
				}
				m_vImportFunctions.push_back( std::move( ifFunc ) );
				++ui32Count;
			}
			_imModule.ui32FunctionCount = ui32Count;
			if ( _imModule.ui32AddressRva ) {
				_imModule.bAddressTerminated = fReadThunk( uint64_t( _imModule.ui32AddressRva ) + uint64_t( ui32Count ) * ui32Width, _imModule.ui64AddressTerminator ) &&
					_imModule.ui64AddressTerminator == 0;
			}
		};

		try {
			if ( HasImportDesc() ) {
				const uint64_t ui64Dir = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
				for ( size_t I = 0; I < m_vImportDesc.size() && I < 4096; ++I ) {
					const MX_IMAGE_IMPORT_DESCRIPTOR * piidDesc = m_vImportDesc[I];
					if ( !piidDesc ) { break; }
					if ( !piidDesc->Characteristics && !piidDesc->FirstThunk && !piidDesc->ForwarderChain && !piidDesc->Name && !piidDesc->TimeDateStamp ) { break; }
					MX_IMPORT_MODULE imModule;
					imModule.ui32Index = uint32_t( I );
					imModule.ui64DescRva = ui64Dir + I * sizeof( MX_IMAGE_IMPORT_DESCRIPTOR );
					imModule.ui32NameRva = piidDesc->Name;
					imModule.ui32OriginalFirstThunk = piidDesc->OriginalFirstThunk;
					imModule.ui32FirstThunk = piidDesc->FirstThunk;
					imModule.ui32TimeDateStamp = piidDesc->TimeDateStamp;
					imModule.ui32ForwarderChain = piidDesc->ForwarderChain;
					imModule.ui32LookupRva = piidDesc->OriginalFirstThunk ? piidDesc->OriginalFirstThunk : piidDesc->FirstThunk;
					imModule.ui32AddressRva = piidDesc->FirstThunk;
					ReadRvaString( _fFile, imModule.ui32NameRva, imModule.sName, 512 );
					m_vImportModules.push_back( imModule );
					fDecode( m_vImportModules.back(), m_vImportModules.size() - 1, false );
				}
			}
			if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT ) ) {
				const uint64_t ui64Dir = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress;
				for ( uint32_t I = 0; I < 4096; ++I ) {
					uint32_t ui32Desc[8] = {};
					if ( !ReadRva( _fFile, ui64Dir + uint64_t( I ) * sizeof( ui32Desc ), ui32Desc, sizeof( ui32Desc ) ) ) { break; }
					bool bAllZero = true;
					for ( auto aVal : ui32Desc ) {
						if ( aVal ) {
							bAllZero = false;
							break;
						}
					}
					if ( bAllZero ) { break; }
					MX_IMPORT_MODULE imModule;
					imModule.bDelay = true;
					imModule.ui32Index = I;
					imModule.ui64DescRva = ui64Dir + uint64_t( I ) * sizeof( ui32Desc );
					std::memcpy( imModule.ui32DelayFields, ui32Desc, sizeof( ui32Desc ) );
					imModule.ui32Attributes = ui32Desc[0];
					const bool bVaBased = !(ui32Desc[0] & 1);
					auto fRva = [&]( uint32_t _ui32Val ) -> uint32_t {
						if ( bVaBased && _ui32Val && uint64_t( _ui32Val ) >= ImageBase() ) { return uint32_t( uint64_t( _ui32Val ) - ImageBase() ); }
						return _ui32Val;
					};
					imModule.ui32NameRva = fRva( ui32Desc[1] );
					imModule.ui32ModuleHandleRva = fRva( ui32Desc[2] );
					imModule.ui32AddressRva = fRva( ui32Desc[3] );
					imModule.ui32LookupRva = fRva( ui32Desc[4] );
					imModule.ui32BoundIatRva = fRva( ui32Desc[5] );
					imModule.ui32UnloadIatRva = fRva( ui32Desc[6] );
					imModule.ui32TimeDateStamp = ui32Desc[7];
					imModule.ui32FirstThunk = imModule.ui32AddressRva;
					imModule.ui32OriginalFirstThunk = imModule.ui32LookupRva;
					ReadRvaString( _fFile, imModule.ui32NameRva, imModule.sName, 512 );
					m_vImportModules.push_back( imModule );
					fDecode( m_vImportModules.back(), m_vImportModules.size() - 1, bVaBased );
				}
			}
			if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT ) ) {
				const uint64_t ui64Dir = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT].VirtualAddress;
				const uint64_t ui64Size = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT].Size;
				uint64_t ui64Pos = 0;
				while ( ui64Pos + 8 <= ui64Size && m_vBoundImports.size() < 4096 ) {
					uint8_t ui8Entry[8];
					if ( !ReadRva( _fFile, ui64Dir + ui64Pos, ui8Entry, sizeof( ui8Entry ) ) ) { break; }
					MX_BOUND_IMPORT biEntry;
					std::memcpy( &biEntry.ui32TimeDateStamp, ui8Entry, 4 );
					uint16_t ui16NameOff;
					std::memcpy( &ui16NameOff, ui8Entry + 4, 2 );
					std::memcpy( &biEntry.ui16Forwarders, ui8Entry + 6, 2 );
					if ( !biEntry.ui32TimeDateStamp && !ui16NameOff && !biEntry.ui16Forwarders ) { break; }
					ReadRvaString( _fFile, ui64Dir + ui16NameOff, biEntry.sName, 512 );
					m_vBoundImports.push_back( biEntry );
					ui64Pos += 8;
					for ( uint16_t J = 0; J < biEntry.ui16Forwarders && ui64Pos + 8 <= ui64Size; ++J ) {
						if ( !ReadRva( _fFile, ui64Dir + ui64Pos, ui8Entry, sizeof( ui8Entry ) ) ) { break; }
						MX_BOUND_IMPORT biFwd;
						biFwd.bForwarder = true;
						std::memcpy( &biFwd.ui32TimeDateStamp, ui8Entry, 4 );
						std::memcpy( &ui16NameOff, ui8Entry + 4, 2 );
						ReadRvaString( _fFile, ui64Dir + ui16NameOff, biFwd.sName, 512 );
						m_vBoundImports.push_back( biFwd );
						ui64Pos += 8;
					}
				}
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Decodes the first version resource (RT_VERSION).
	 *
	 * \param _viInfo Receives the version information.
	 * \return Returns true if a version resource was found and decoded.
	 **/
	bool CPeObject::GetVersionInfo( MX_VERSION_INFO &_viInfo ) const {
		_viInfo = MX_VERSION_INFO();
		try {
			std::vector<MX_EXTRACTED_RESOURCE> vResources;
			GetAllResources( vResources );
			for ( size_t I = 0; I < vResources.size(); ++I ) {
				if ( vResources[I].vDirEntries.size() && vResources[I].vDirEntries[0].NameId == 16 && vResources[I].vResourceData.size() ) {
					DecodeVersionBlock( vResources[I].vResourceData.data(), vResources[I].vResourceData.size(), 0, vResources[I].vResourceData.size(), 0, _viInfo );
					if ( _viInfo.bHasFixed || _viInfo.vStrings.size() ) { return true; }
				}
			}
		}
		catch ( ... ) {
			_viInfo = MX_VERSION_INFO();
		}
		return false;
	}

	/**
	 * Reads the whole file once to compute its checksum, hashes, CRC-32, and entropy.
	 *
	 * \param _fFile The file.
	 * \return Returns true if the whole file was read.
	 **/
	bool CPeObject::ComputeFileStats( CFile &_fFile ) {
		if ( !m_ui64FileSize || m_ui64FileSize > 1024ULL * 1024ULL * 1024ULL ) { return false; }
		try {
			constexpr uint32_t ui32Chunk = 1024 * 1024;
			std::vector<uint8_t> vBuffer( ui32Chunk );
			CHashes::MX_ALL aHashes;
			CCrc::Init();
			const uint32_t * pui32Table = CCrc::StdTable();
			uint32_t ui32Crc = UINT32_MAX;
			uint64_t ui64Counts[256] = {};
			uint64_t ui64Sum = 0;
			const uint64_t ui64CheckSumOff = uint64_t( m_uiWinOptHeaderOffset ) + 64;

			_fFile.MovePointerTo( 0 );
			uint64_t ui64Pos = 0;
			while ( ui64Pos < m_ui64FileSize ) {
				const uint32_t ui32Want = uint32_t( std::min<uint64_t>( ui32Chunk, m_ui64FileSize - ui64Pos ) );
				if ( _fFile.Read( vBuffer.data(), ui32Want ) != ui32Want ) { return false; }
				aHashes.Update( vBuffer.data(), ui32Want );
				for ( uint32_t I = 0; I < ui32Want; ++I ) {
					const uint8_t ui8Byte = vBuffer[I];
					ui32Crc = (ui32Crc >> 8) ^ pui32Table[ui8Byte^(ui32Crc&0xFF)];
					++ui64Counts[ui8Byte];
				}
				for ( uint64_t J = ui64CheckSumOff; J < ui64CheckSumOff + 4; ++J ) {
					if ( J >= ui64Pos && J < ui64Pos + ui32Want ) { vBuffer[size_t(J-ui64Pos)] = 0; }
				}
				for ( uint32_t I = 0; I < ui32Want; I += 2 ) {
					const uint32_t ui32Word = uint32_t( vBuffer[I] ) | ((I + 1 < ui32Want) ? (uint32_t( vBuffer[I+1] ) << 8) : 0);
					ui64Sum += ui32Word;
					ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
				}
				ui64Pos += ui32Want;
			}
			ui64Sum = (ui64Sum & 0xFFFF) + (ui64Sum >> 16);
			m_ui32ComputedChecksum = uint32_t( ui64Sum + m_ui64FileSize );
			m_ui32Crc32 = ~ui32Crc;
			m_dFileEntropy = Entropy( ui64Counts, m_ui64FileSize );
			aHashes.mMd5.Final( m_ui8Md5 );
			aHashes.sSha1.Final( m_ui8Sha1 );
			aHashes.sSha256.Final( m_ui8Sha256 );
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Finds and decodes the Rich header in the DOS stub.
	 **/
	void CPeObject::DecodeRichHeader() {
		m_vRichEntries.clear();
		m_bHasRich = false;
		const size_t sBase = sizeof( m_dhDosHeader );
		const size_t sTotal = sBase + m_vDosStub.size();
		auto fRead32 = [&]( size_t _sOff ) -> uint32_t {
			uint32_t ui32Ret = 0;
			for ( size_t I = 0; I < 4; ++I ) {
				const size_t sPos = _sOff + I;
				const uint8_t ui8Byte = sPos < sBase ? reinterpret_cast<const uint8_t *>(&m_dhDosHeader)[sPos] : m_vDosStub[sPos-sBase];
				ui32Ret |= uint32_t( ui8Byte ) << (I * 8);
			}
			return ui32Ret;
		};
		if ( sTotal < sBase + 16 ) { return; }
		for ( size_t sRich = sBase; sRich + 8 <= sTotal; sRich += 4 ) {
			if ( fRead32( sRich ) != 0x68636952 ) { continue; }
			const uint32_t ui32Key = fRead32( sRich + 4 );
			for ( size_t sDans = sRich; sDans >= sBase + 4; ) {
				sDans -= 4;
				if ( (fRead32( sDans ) ^ ui32Key) == 0x536E6144 ) {
					m_bHasRich = true;
					m_ui32RichOffset = uint32_t( sDans ) + m_uiDosHeaderOffset;
					m_ui32RichKey = ui32Key;
					for ( size_t sEntry = sDans + 16; sEntry + 8 <= sRich && m_vRichEntries.size() < 1024; sEntry += 8 ) {
						const uint32_t ui32CompId = fRead32( sEntry ) ^ ui32Key;
						MX_RICH_ENTRY reEntry;
						reEntry.ui16ProductId = uint16_t( ui32CompId >> 16 );
						reEntry.ui16Build = uint16_t( ui32CompId );
						reEntry.ui32Count = fRead32( sEntry + 4 ) ^ ui32Key;
						m_vRichEntries.push_back( reEntry );
					}
					return;
				}
			}
			return;
		}
	}

	/**
	 * Decodes the debug directory, the TLS directory, the load configuration, the CLR header, the delay-load table, and the
	 *	certificate table.  Failures are not errors; whatever cannot be decoded is left empty.
	 *
	 * \param _fFile The file.
	 **/
	void CPeObject::DecodeExtraDirectories( CFile &_fFile ) {
		auto fReadRva = [&]( uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) -> bool {
			return ReadRelocBytes( _ui64Rva, _pvDst, _ui32Size ) == _ui32Size;
		};
		const uint32_t ui32PtrSize = Is64() ? 8 : 4;

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_DEBUG ) ) {
			const uint32_t ui32Count = std::min<uint32_t>( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].Size / sizeof( MX_IMAGE_DEBUG_DIRECTORY ), 64 );
			for ( uint32_t I = 0; I < ui32Count; ++I ) {
				MX_DEBUG_INFO diInfo = {};
				if ( !fReadRva( uint64_t( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_DEBUG].VirtualAddress ) + I * sizeof( MX_IMAGE_DEBUG_DIRECTORY ), &diInfo.iddDir, sizeof( diInfo.iddDir ) ) ) { break; }
				const uint32_t ui32DataSize = std::min<uint32_t>( diInfo.iddDir.SizeOfData, 4096 );
				std::vector<uint8_t> vData;
				if ( ui32DataSize && (diInfo.iddDir.Type == MX_IMAGE_DEBUG_TYPE_CODEVIEW || diInfo.iddDir.Type == 20) ) {
					vData.resize( ui32DataSize );
					bool bRead = false;
					if ( diInfo.iddDir.PointerToRawData ) { bRead = ReadFileAt( _fFile, diInfo.iddDir.PointerToRawData, vData.data(), ui32DataSize ); }
					if ( !bRead && diInfo.iddDir.AddressOfRawData ) { bRead = fReadRva( diInfo.iddDir.AddressOfRawData, vData.data(), ui32DataSize ); }
					if ( !bRead ) { vData.clear(); }
				}
				if ( diInfo.iddDir.Type == MX_IMAGE_DEBUG_TYPE_CODEVIEW && vData.size() >= 24 ) {
					uint32_t ui32Sig;
					std::memcpy( &ui32Sig, vData.data(), sizeof( ui32Sig ) );
					size_t sPath = 0;
					if ( ui32Sig == 0x53445352 ) {
						diInfo.bCodeView = true;
						diInfo.bRsds = true;
						std::memcpy( diInfo.ui8Guid, vData.data() + 4, 16 );
						std::memcpy( &diInfo.ui32Age, vData.data() + 20, 4 );
						sPath = 24;
					}
					else if ( ui32Sig == 0x3031424E && vData.size() >= 16 ) {
						diInfo.bCodeView = true;
						std::memcpy( diInfo.ui8Guid, vData.data() + 8, 4 );
						std::memcpy( &diInfo.ui32Age, vData.data() + 12, 4 );
						sPath = 16;
					}
					if ( diInfo.bCodeView ) {
						for ( size_t J = sPath; J < vData.size() && vData[J]; ++J ) { diInfo.sPdbPath.push_back( char( vData[J] ) ); }
					}
				}
				else if ( diInfo.iddDir.Type == 20 && vData.size() >= 4 ) {
					std::memcpy( &diInfo.ui32ExDllCharacteristics, vData.data(), 4 );
				}
				m_vDebugInfo.push_back( diInfo );
			}
		}

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_TLS ) ) {
			uint64_t ui64CallBacks = 0;
			const uint64_t ui64Rva = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress;
			if ( fReadRva( ui64Rva + ui32PtrSize * 3, &ui64CallBacks, ui32PtrSize ) && ui64CallBacks >= m_uiImageBase ) {
				uint64_t ui64List = ui64CallBacks - m_uiImageBase;
				for ( uint32_t I = 0; I < 1024; ++I ) {
					uint64_t ui64Callback = 0;
					if ( !fReadRva( ui64List + uint64_t( I ) * ui32PtrSize, &ui64Callback, ui32PtrSize ) || !ui64Callback ) { break; }
					++m_ui32TlsCallbacks;
				}
			}
		}

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG ) ) {
			uint8_t ui8Config[0x100] = {};
			const uint64_t ui64Rva = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG].VirtualAddress;
			uint32_t ui32Size = 0;
			if ( fReadRva( ui64Rva, &ui32Size, sizeof( ui32Size ) ) && ui32Size >= 8 ) {
				const uint32_t ui32Read = uint32_t( ReadRelocBytes( ui64Rva, ui8Config, std::min<uint32_t>( ui32Size, sizeof( ui8Config ) ) ) );
				const uint32_t ui32Have = std::min( ui32Read, ui32Size );
				m_ui32LoadConfigSize = ui32Size;
				auto fField = [&]( uint32_t _ui32Off, uint32_t _ui32Len, uint64_t &_ui64Dst ) {
					if ( _ui32Off + _ui32Len <= ui32Have ) {
						_ui64Dst = 0;
						std::memcpy( &_ui64Dst, ui8Config + _ui32Off, _ui32Len );
					}
				};
				uint64_t ui64GuardFlags = 0;
				if ( Is64() ) {
					fField( 0x58, 8, m_ui64SecurityCookie );
					fField( 0x68, 8, m_ui64SafeSehCount );
					fField( 0x88, 8, m_ui64GuardCfCount );
					fField( 0x90, 4, ui64GuardFlags );
				}
				else {
					fField( 0x3C, 4, m_ui64SecurityCookie );
					fField( 0x44, 4, m_ui64SafeSehCount );
					fField( 0x54, 4, m_ui64GuardCfCount );
					fField( 0x58, 4, ui64GuardFlags );
				}
				m_ui32GuardFlags = uint32_t( ui64GuardFlags );
			}
		}

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR ) ) {
			uint8_t ui8Cor[24] = {};
			if ( fReadRva( m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress, ui8Cor, sizeof( ui8Cor ) ) ) {
				m_bClr = true;
				std::memcpy( &m_ui16ClrMajor, ui8Cor + 4, 2 );
				std::memcpy( &m_ui16ClrMinor, ui8Cor + 6, 2 );
				std::memcpy( &m_ui32ClrFlags, ui8Cor + 16, 4 );
			}
		}

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT ) ) {
			const uint64_t ui64Rva = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress;
			for ( uint32_t I = 0; I < 4096; ++I ) {
				uint32_t ui32Desc[8] = {};
				if ( !fReadRva( ui64Rva + uint64_t( I ) * sizeof( ui32Desc ), ui32Desc, sizeof( ui32Desc ) ) ) { break; }
				bool bAllZero = true;
				for ( auto aVal : ui32Desc ) {
					if ( aVal ) {
						bAllZero = false;
						break;
					}
				}
				if ( bAllZero ) { break; }
				++m_ui32DelayImports;
			}
		}

		if ( HasDirectory( MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) ) {
			uint64_t ui64Off = m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress;
			const uint64_t ui64End = std::min<uint64_t>( ui64Off + m_vDataDirectories[MX_IMAGE_DIRECTORY_ENTRY_SECURITY].Size, m_ui64FileSize );
			while ( ui64Off + 8 <= ui64End && m_vCertificates.size() < 32 ) {
				uint8_t ui8Hdr[8];
				if ( !ReadFileAt( _fFile, ui64Off, ui8Hdr, sizeof( ui8Hdr ) ) ) { break; }
				MX_CERTIFICATE cCert;
				cCert.ui64FileOffset = ui64Off;
				std::memcpy( &cCert.ui32Length, ui8Hdr, 4 );
				std::memcpy( &cCert.ui16Revision, ui8Hdr + 4, 2 );
				std::memcpy( &cCert.ui16Type, ui8Hdr + 6, 2 );
				if ( cCert.ui32Length < 8 ) { break; }
				m_vCertificates.push_back( cCert );
				ui64Off += (uint64_t( cCert.ui32Length ) + 7) & ~uint64_t( 7 );
			}
		}
	}

	/**
	 * Reads bytes at a file offset by opening the file.
	 *
	 * \param _ui64Offset The file offset.
	 * \param _pvDst Receives the bytes.
	 * \param _ui32Size The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeObject::ReadFileBytes( uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size ) const {
		if ( !_ui32Size ) { return true; }
		if ( !_pvDst || m_wsPath.empty() || _ui64Offset > m_ui64FileSize || uint64_t( _ui32Size ) > m_ui64FileSize - _ui64Offset ) { return false; }
		CFile fFile;
		if ( !fFile.OpenFile( m_wsPath.c_str(), TRUE ) ) { return false; }
		return ReadFileAt( fFile, _ui64Offset, _pvDst, _ui32Size );
	}

	/**
	 * Reads bytes at a file offset.
	 *
	 * \param _fFile The open file.
	 * \param _ui64Offset The file offset.
	 * \param _pvDst Receives the bytes.
	 * \param _ui32Size The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeObject::ReadFileAt( CFile &_fFile, uint64_t _ui64Offset, void * _pvDst, uint32_t _ui32Size ) const {
		if ( _ui64Offset > m_ui64FileSize || uint64_t( _ui32Size ) > m_ui64FileSize - _ui64Offset ) { return false; }
		if ( _fFile.MovePointerTo( _ui64Offset ) != _ui64Offset ) { return false; }
		return _fFile.Read( _pvDst, _ui32Size ) == _ui32Size;
	}

	/**
	 * Checks the headers and sections for errors and oddities and fills m_vFindings.
	 **/
	void CPeObject::Validate() {
		m_vFindings.clear();
		auto fIsPow2 = []( uint64_t _ui64Val ) { return _ui64Val && !(_ui64Val & (_ui64Val - 1)); };
		const uint32_t ui32FileAlign = FileAlignment();
		const uint32_t ui32SectAlign = SectionAlignment();
		const bool bFileAlignOk = fIsPow2( ui32FileAlign ) && ui32FileAlign <= 0x10000 && (ui32FileAlign >= 512 || ui32FileAlign == ui32SectAlign);

		if ( m_vSections.empty() ) { AddFinding( MX_F_NO_SECTIONS, MX_FS_ERROR ); }
		if ( !bFileAlignOk ) { AddFinding( MX_F_FILE_ALIGNMENT, MX_FS_WARNING, 0, ui32FileAlign ); }
		if ( !fIsPow2( ui32SectAlign ) || ui32SectAlign < ui32FileAlign ) { AddFinding( MX_F_SECTION_ALIGNMENT, MX_FS_ERROR, 0, ui32SectAlign, ui32FileAlign ); }

		const uint64_t ui64HeadersEnd = uint64_t( m_uiSectionsOffset ) + m_vSections.size() * sizeof( MX_IMAGE_SECTION_HEADER );
		if ( SizeOfHeaders() < ui64HeadersEnd ) { AddFinding( MX_F_SIZE_OF_HEADERS, MX_FS_ERROR, 0, SizeOfHeaders(), ui64HeadersEnd ); }
		else if ( bFileAlignOk && (SizeOfHeaders() % ui32FileAlign) ) { AddFinding( MX_F_SIZE_OF_HEADERS, MX_FS_WARNING, 0, SizeOfHeaders(), ui64HeadersEnd ); }

		if ( m_bFileStats ) {
			if ( !StoredChecksum() ) { AddFinding( MX_F_CHECKSUM_ZERO, MX_FS_INFO ); }
			else if ( StoredChecksum() != m_ui32ComputedChecksum ) { AddFinding( MX_F_CHECKSUM_MISMATCH, MX_FS_WARNING, 0, StoredChecksum(), m_ui32ComputedChecksum ); }
		}

		const uint32_t ui32Entry = m_woWinOpt.AddressOfEntryPoint;
		if ( ui32Entry ) {
			const uint32_t ui32Sect = SectionByRva( ui32Entry );
			if ( ui32Sect == MX_ERROR ) {
				if ( ui32Entry >= SizeOfHeaders() ) { AddFinding( MX_F_ENTRY_OUTSIDE_SECTIONS, MX_FS_WARNING, 0, ui32Entry ); }
			}
			else if ( !(m_vSections[ui32Sect].Characteristics & (MX_IMAGE_SCN_MEM_EXECUTE | MX_IMAGE_SCN_CNT_CODE)) ) {
				AddFinding( MX_F_ENTRY_NOT_EXECUTABLE, MX_FS_WARNING, ui32Sect, ui32Entry );
			}
		}

		uint64_t ui64ImageEnd = 0;
		for ( size_t I = 0; I < m_vSections.size(); ++I ) {
			const MX_IMAGE_SECTION_HEADER & ishSect = m_vSections[I];
			const uint64_t ui64RawEnd = uint64_t( ishSect.PointerToRawData ) + ishSect.SizeOfRawData;
			if ( ishSect.SizeOfRawData && ui64RawEnd > m_ui64FileSize ) { AddFinding( MX_F_SECTION_BEYOND_EOF, MX_FS_ERROR, uint32_t( I ), ui64RawEnd, m_ui64FileSize ); }
			if ( ishSect.SizeOfRawData && bFileAlignOk && (ishSect.PointerToRawData % ui32FileAlign) ) { AddFinding( MX_F_SECTION_RAW_MISALIGNED, MX_FS_WARNING, uint32_t( I ), ishSect.PointerToRawData, ui32FileAlign ); }
			if ( fIsPow2( ui32SectAlign ) && (ishSect.VirtualAddress % ui32SectAlign) ) { AddFinding( MX_F_SECTION_VA_MISALIGNED, MX_FS_ERROR, uint32_t( I ), ishSect.VirtualAddress, ui32SectAlign ); }
			if ( (ishSect.Characteristics & MX_IMAGE_SCN_MEM_WRITE) && (ishSect.Characteristics & MX_IMAGE_SCN_MEM_EXECUTE) ) { AddFinding( MX_F_SECTION_WRITE_EXECUTE, MX_FS_WARNING, uint32_t( I ) ); }

			const uint64_t ui64VSize = ishSect.Misc.VirtualSize ? ishSect.Misc.VirtualSize : ishSect.SizeOfRawData;
			ui64ImageEnd = std::max( ui64ImageEnd, uint64_t( ishSect.VirtualAddress ) + ui64VSize );
			for ( size_t J = 0; J < I; ++J ) {
				const MX_IMAGE_SECTION_HEADER & ishOther = m_vSections[J];
				if ( ishSect.SizeOfRawData && ishOther.SizeOfRawData &&
					ishSect.PointerToRawData < uint64_t( ishOther.PointerToRawData ) + ishOther.SizeOfRawData &&
					ishOther.PointerToRawData < ui64RawEnd ) {
					AddFinding( MX_F_SECTION_RAW_OVERLAP, MX_FS_WARNING, uint32_t( I ), J );
				}
				const uint64_t ui64OtherVSize = ishOther.Misc.VirtualSize ? ishOther.Misc.VirtualSize : ishOther.SizeOfRawData;
				if ( ui64VSize && ui64OtherVSize &&
					ishSect.VirtualAddress < uint64_t( ishOther.VirtualAddress ) + ui64OtherVSize &&
					ishOther.VirtualAddress < uint64_t( ishSect.VirtualAddress ) + ui64VSize ) {
					AddFinding( MX_F_SECTION_VA_OVERLAP, MX_FS_ERROR, uint32_t( I ), J );
				}
			}
		}
		if ( m_vSections.size() && fIsPow2( ui32SectAlign ) ) {
			const uint64_t ui64Expected = (ui64ImageEnd + ui32SectAlign - 1) & ~uint64_t( ui32SectAlign - 1 );
			if ( SizeOfImage() != ui64Expected ) { AddFinding( MX_F_SIZE_OF_IMAGE, SizeOfImage() < ui64ImageEnd ? MX_FS_ERROR : MX_FS_WARNING, 0, SizeOfImage(), ui64Expected ); }
		}

		for ( uint32_t I = 0; I < uint32_t( m_vDataDirectories.size() ); ++I ) {
			if ( !HasDirectory( I ) ) { continue; }
			const uint64_t ui64End = uint64_t( m_vDataDirectories[I].VirtualAddress ) + m_vDataDirectories[I].Size;
			if ( I == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
				if ( ui64End > m_ui64FileSize ) { AddFinding( MX_F_CERTIFICATE_OUTSIDE, MX_FS_ERROR, I, m_vDataDirectories[I].VirtualAddress, m_vDataDirectories[I].Size ); }
			}
			else if ( ui64End > SizeOfImage() ) {
				AddFinding( MX_F_DIRECTORY_OUTSIDE, MX_FS_WARNING, I, m_vDataDirectories[I].VirtualAddress, m_vDataDirectories[I].Size );
			}
		}

		if ( m_ui64OverlaySize ) { AddFinding( MX_F_OVERLAY, MX_FS_INFO, 0, m_ui64OverlayOffset, m_ui64OverlaySize ); }
	}

	/**
	 * Adds a validation finding.
	 *
	 * \param _fFinding The finding.
	 * \param _fsSeverity How serious it is.
	 * \param _ui32Index A section or directory index.
	 * \param _ui64Value0 A value.
	 * \param _ui64Value1 A value.
	 **/
	void CPeObject::AddFinding( MX_FINDING _fFinding, MX_FINDING_SEVERITY _fsSeverity, uint32_t _ui32Index, uint64_t _ui64Value0, uint64_t _ui64Value1 ) {
		if ( m_vFindings.size() >= 512 ) { return; }
		MX_VALIDATION_FINDING vfFinding;
		vfFinding.fFinding = _fFinding;
		vfFinding.fsSeverity = _fsSeverity;
		vfFinding.ui32Index = _ui32Index;
		vfFinding.ui64Value0 = _ui64Value0;
		vfFinding.ui64Value1 = _ui64Value1;
		m_vFindings.push_back( vfFinding );
	}

	/**
	 * Decodes one block of a version resource and its children.
	 *
	 * \param _pui8Data The version resource.
	 * \param _sSize The size of the version resource.
	 * \param _sOffset The offset of the block.
	 * \param _sEnd The end of the parent block.
	 * \param _ui32Depth The depth of the block (0 for VS_VERSIONINFO).
	 * \param _viInfo Receives the decoded information.
	 * \return Returns the offset just past the block, or _sEnd if the block is malformed.
	 **/
	size_t CPeObject::DecodeVersionBlock( const uint8_t * _pui8Data, size_t _sSize, size_t _sOffset, size_t _sEnd, uint32_t _ui32Depth, MX_VERSION_INFO &_viInfo ) {
		auto fRead16 = [&]( size_t _sOff ) -> uint16_t { return uint16_t( _pui8Data[_sOff] | (_pui8Data[_sOff+1] << 8) ); };
		auto fRead32 = [&]( size_t _sOff ) -> uint32_t { return uint32_t( fRead16( _sOff ) ) | (uint32_t( fRead16( _sOff + 2 ) ) << 16); };
		auto fAlign4 = []( size_t _sOff ) -> size_t { return (_sOff + 3) & ~size_t( 3 ); };
		_sEnd = std::min( _sEnd, _sSize );
		if ( _ui32Depth > 4 || _sOffset + 6 > _sEnd ) { return _sEnd; }
		const uint16_t ui16Length = fRead16( _sOffset );
		const uint16_t ui16ValueLength = fRead16( _sOffset + 2 );
		const uint16_t ui16Type = fRead16( _sOffset + 4 );
		if ( ui16Length < 6 ) { return _sEnd; }
		const size_t sBlockEnd = std::min( _sOffset + ui16Length, _sEnd );

		std::wstring wsKey;
		size_t sPos = _sOffset + 6;
		while ( sPos + 2 <= sBlockEnd ) {
			const wchar_t wcChar = wchar_t( fRead16( sPos ) );
			sPos += 2;
			if ( !wcChar ) { break; }
			wsKey.push_back( wcChar );
		}
		const size_t sValue = std::min( fAlign4( sPos ), sBlockEnd );
		const size_t sValueBytes = std::min<size_t>( ui16Type == 1 ? size_t( ui16ValueLength ) * 2 : ui16ValueLength, sBlockEnd - sValue );

		if ( _ui32Depth == 0 && sValueBytes >= 52 && fRead32( sValue ) == 0xFEEF04BD ) {
			_viInfo.bHasFixed = true;
			_viInfo.ui32FileVersionMs = fRead32( sValue + 8 );
			_viInfo.ui32FileVersionLs = fRead32( sValue + 12 );
			_viInfo.ui32ProductVersionMs = fRead32( sValue + 16 );
			_viInfo.ui32ProductVersionLs = fRead32( sValue + 20 );
			_viInfo.ui32FileFlags = fRead32( sValue + 28 ) & fRead32( sValue + 24 );
			_viInfo.ui32FileOs = fRead32( sValue + 32 );
			_viInfo.ui32FileType = fRead32( sValue + 36 );
		}
		else if ( _ui32Depth == 3 && ui16Type == 1 && _viInfo.vStrings.size() < 256 ) {
			MX_VERSION_STRING vsString;
			vsString.wsKey = wsKey;
			for ( size_t I = sValue; I + 2 <= sValue + sValueBytes; I += 2 ) {
				const wchar_t wcChar = wchar_t( fRead16( I ) );
				if ( !wcChar ) { break; }
				vsString.wsValue.push_back( wcChar );
			}
			_viInfo.vStrings.push_back( vsString );
		}

		if ( _ui32Depth < 3 ) {
			size_t sChild = fAlign4( sValue + sValueBytes );
			while ( sChild + 6 <= sBlockEnd ) {
				const size_t sNext = DecodeVersionBlock( _pui8Data, _sSize, sChild, sBlockEnd, _ui32Depth + 1, _viInfo );
				if ( sNext <= sChild ) { break; }
				sChild = fAlign4( sNext );
			}
		}
		return sBlockEnd;
	}

	/**
	 * Computes the Shannon entropy of a histogram.
	 *
	 * \param _pui64Counts The 256 byte counts.
	 * \param _ui64Total The total number of bytes.
	 * \return Returns the entropy in bits per byte.
	 **/
	double CPeObject::Entropy( const uint64_t * _pui64Counts, uint64_t _ui64Total ) {
		if ( !_ui64Total ) { return 0.0; }
		double dRet = 0.0;
		for ( size_t I = 0; I < 256; ++I ) {
			if ( _pui64Counts[I] ) {
				const double dP = double( _pui64Counts[I] ) / double( _ui64Total );
				dRet -= dP * std::log2( dP );
			}
		}
		return dRet;
	}

}	// namespace mx
