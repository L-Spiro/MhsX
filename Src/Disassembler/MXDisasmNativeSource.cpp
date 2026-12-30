#include "MXDisasmNativeSource.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <chrono>


namespace mx {

	CDisasmNativeSource::CDisasmNativeSource( std::unique_ptr<CAccess> _upAccess ) :
		m_upAccess( std::move( _upAccess ) ) {
		ReadModules();
	}
	CDisasmNativeSource::~CDisasmNativeSource() {
	}

	// == Functions.
	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmNativeSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		_sSpaceInfo = MX_SPACE();
		if ( _sSpace >= m_vModules.size() ) { return false; }
		const MX_MODULE_INFO & miModule = m_vModules[_sSpace];
		try {
			_sSpaceInfo.swsName = miModule.mModule.swsName;
		}
		catch ( ... ) {}
		_sSpaceInfo.ui64First = miModule.mModule.ui64Base;
		_sSpaceInfo.ui64Size = miModule.mModule.ui64Size;
		_sSpaceInfo.ui32Architecture = miModule.ui32Architecture;
		_sSpaceInfo.ui32Flags = MX_SF_CODE | MX_SF_LIVE;
		_sSpaceInfo.ui32Region = miModule.ui32Region;
		return true;
	}

	/**
	 * Reads bytes from a module.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmNativeSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !m_upAccess || !_pui8Dst || _sSpace >= m_vModules.size() ) { return 0; }
		const MX_MODULE & mModule = m_vModules[_sSpace].mModule;
		if ( _ui64Address < mModule.ui64Base || _ui64Address - mModule.ui64Base >= mModule.ui64Size ) { return 0; }
		const size_t sSize = size_t( std::min<uint64_t>( _sSize, mModule.ui64Size - (_ui64Address - mModule.ui64Base) ) );
		return std::min( m_upAccess->Read( _ui64Address, _pui8Dst, sSize ), sSize );
	}

	/**
	 * Writes the memory of the process.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address of the first byte.
	 * \param _pui8Src The new bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CDisasmNativeSource::WriteMemory( size_t _sSpace, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !m_upAccess || !_pui8Src || _sSpace >= m_vModules.size() || !m_upAccess->Writable() ) { return 0; }
		const MX_MODULE & mModule = m_vModules[_sSpace].mModule;
		if ( _ui64Address < mModule.ui64Base || _ui64Address - mModule.ui64Base >= mModule.ui64Size ) { return 0; }
		const size_t sSize = size_t( std::min<uint64_t>( _sSize, mModule.ui64Size - (_ui64Address - mModule.ui64Base) ) );
		return std::min( m_upAccess->Write( _ui64Address, _pui8Src, sSize ), sSize );
	}

	/**
	 * Lists the modules again (at most about once a second).
	 *
	 * \return Returns true if modules were loaded or unloaded, or the process can no longer be read.
	 **/
	bool CDisasmNativeSource::Refresh() {
		if ( !m_upAccess || !m_upAccess->Attached() ) {
			const bool bChanged = !m_vModules.empty();
			m_vModules.clear();
			return bChanged;
		}
		const uint64_t ui64Now = NowMs();
		if ( ui64Now - m_ui64LastList < 1000 ) { return false; }
		return ReadModules();
	}

	/**
	 * Gets the names known in a module: its own symbols and the exports its import slots point to.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSymbols Receives the symbols.
	 **/
	void CDisasmNativeSource::Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const {
		_vSymbols.clear();
		if ( !m_upAccess || _sSpace >= m_vModules.size() ) { return; }
		try {
			const MX_MODULE_INFO & miModule = m_vModules[_sSpace];
			Parse( miModule );
			_vSymbols = miModule.vSymbols;
			const uint32_t ui32Ptr = miModule.hHeaders.PointerBytes();
			const CSecureWString swsImp = _DEC_WS_249396F2___imp_;
			for ( const auto & iImport : miModule.vImports ) {
				const uint64_t ui64Slot = miModule.mModule.ui64Base + iImport.ui64SlotRva;
				uint8_t ui8Bytes[8] = {};
				if ( m_upAccess->Read( ui64Slot, ui8Bytes, ui32Ptr ) != ui32Ptr ) { continue; }
				uint64_t ui64Target = 0;
				for ( uint32_t I = ui32Ptr; I--; ) { ui64Target = (ui64Target << 8) | ui8Bytes[I]; }
				CSecureWString swsName;
				if ( !ui64Target || !ExportName( ui64Target, swsName ) ) { continue; }
				MX_SYMBOL sSym;
				sSym.swsName = swsName;
				sSym.ui64Address = ui64Target;
				sSym.ui8Kind = MX_SK_EXTERNAL;
				_vSymbols.push_back( sSym );
				if ( CDisasmPeImage::ImportName( iImport ).empty() ) {
					const size_t sDot = swsName.find( L'.' );
					MX_SYMBOL sSlot;
					sSlot.swsName = swsImp;
					sSlot.swsName += (sDot == CSecureWString::npos) ? swsName : CSecureWString( swsName.substr( sDot + 1 ) );
					sSlot.ui64Address = ui64Slot;
					sSlot.ui8Kind = MX_SK_IMPORT;
					_vSymbols.push_back( sSlot );
				}
			}
		}
		catch ( ... ) { _vSymbols.clear(); }
	}

	/**
	 * Gets the segments of a module: its headers and its sections.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vSegments Receives the segments, sorted by address.
	 **/
	void CDisasmNativeSource::Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const {
		_vSegments.clear();
		if ( _sSpace >= m_vModules.size() ) { return; }
		const MX_MODULE_INFO & miModule = m_vModules[_sSpace];
		if ( !miModule.bHeaders ) {
			CDisasmSource::Segments( _sSpace, _vSegments );
			return;
		}
		CDisasmPeImage::SectionSegments( miModule.hHeaders, miModule.mModule.ui64Base, _vSegments );
		if ( _vSegments.empty() ) { CDisasmSource::Segments( _sSpace, _vSegments ); }
	}

	/**
	 * Gets what a module imports.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vImports Receives the imports, sorted by the address of their slots.
	 **/
	void CDisasmNativeSource::Imports( size_t _sSpace, std::vector<MX_IMPORT_INFO> &_vImports ) const {
		_vImports.clear();
		if ( !m_upAccess || _sSpace >= m_vModules.size() ) { return; }
		const MX_MODULE_INFO & miModule = m_vModules[_sSpace];
		Parse( miModule );
		CDisasmPeImage::ImportInfo( miModule.vImports, miModule.mModule.ui64Base, _vImports );
	}

	/**
	 * Gets what a module exports.
	 *
	 * \param _sSpace The index of the space.
	 * \param _vExports Receives the exports, sorted by address.
	 **/
	void CDisasmNativeSource::Exports( size_t _sSpace, std::vector<MX_EXPORT_INFO> &_vExports ) const {
		_vExports.clear();
		if ( !m_upAccess || _sSpace >= m_vModules.size() ) { return; }
		const MX_MODULE_INFO & miModule = m_vModules[_sSpace];
		Parse( miModule );
		CDisasmPeImage::ExportInfo( miModule.hHeaders, miModule.vExports, miModule.mModule.ui64Base, _vExports );
	}

	/**
	 * Lists the modules (done when the source is made and by Refresh()).
	 *
	 * \return Returns true if the list changed.
	 **/
	bool CDisasmNativeSource::ReadModules() {
		m_ui64LastList = NowMs();
		if ( !m_upAccess ) { return false; }
		try {
			std::vector<MX_MODULE> vModules;
			if ( !m_upAccess->Attached() || !m_upAccess->Modules( vModules ) ) { vModules.clear(); }
			vModules.erase( std::remove_if( vModules.begin(), vModules.end(), []( const MX_MODULE &_mM ) {
				return !_mM.ui64Size || _mM.ui64Base + _mM.ui64Size < _mM.ui64Base;
			} ), vModules.end() );
			const uint64_t ui64Main = m_upAccess->MainModuleBase();
			std::stable_sort( vModules.begin(), vModules.end(), [ui64Main]( const MX_MODULE &_mL, const MX_MODULE &_mR ) {
				const bool bL = _mL.ui64Base == ui64Main, bR = _mR.ui64Base == ui64Main;
				if ( bL != bR ) { return bL; }
				return _mL.ui64Base < _mR.ui64Base;
			} );
			bool bSame = vModules.size() == m_vModules.size();
			for ( size_t I = 0; bSame && I < vModules.size(); ++I ) {
				const MX_MODULE & mOld = m_vModules[I].mModule;
				bSame = mOld.ui64Base == vModules[I].ui64Base && mOld.ui64Size == vModules[I].ui64Size && mOld.swsName == vModules[I].swsName;
			}
			m_b32 = m_upAccess->Is32Bit();
			m_swsName = m_upAccess->Name();
			if ( bSame ) { return false; }
			std::vector<MX_MODULE_INFO> vNew;
			vNew.reserve( vModules.size() );
			for ( const auto & mModule : vModules ) {
				auto aOld = std::find_if( m_vModules.begin(), m_vModules.end(), [&]( const MX_MODULE_INFO &_miM ) {
					return _miM.mModule.ui64Base == mModule.ui64Base && _miM.mModule.ui64Size == mModule.ui64Size && _miM.mModule.swsName == mModule.swsName;
				} );
				if ( aOld != m_vModules.end() ) {
					vNew.push_back( std::move( (*aOld) ) );
					continue;
				}
				MX_MODULE_INFO miInfo;
				miInfo.mModule = mModule;
				miInfo.ui32Region = m_ui32NextRegion++;
				const CModuleImage miImage( (*m_upAccess), mModule );
				miInfo.bHeaders = miImage.ReadHeaders( miInfo.hHeaders );
				if ( miInfo.bHeaders ) {
					miInfo.hHeaders.ui64ImageBase = mModule.ui64Base;
					miInfo.ui32Architecture = miInfo.hHeaders.b64 ? MX_DA_X86_64 : MX_DA_X86_32;
				}
				else {
					miInfo.hHeaders.b64 = !m_b32;
					miInfo.ui32Architecture = m_b32 ? MX_DA_X86_32 : MX_DA_X86_64;
				}
				vNew.push_back( std::move( miInfo ) );
			}
			m_vModules = std::move( vNew );
			return true;
		}
		catch ( ... ) {
			m_vModules.clear();
			return true;
		}
	}

	/**
	 * Reads bytes at an address relative to the base of the module.
	 *
	 * \param _ui64Rva The relative address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes read from the start.
	 **/
	size_t CDisasmNativeSource::CModuleImage::ReadRva( uint64_t _ui64Rva, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || _ui64Rva >= m_mModule.ui64Size ) { return 0; }
		const size_t sSize = size_t( std::min<uint64_t>( _sSize, m_mModule.ui64Size - _ui64Rva ) );
		return std::min( m_aAccess.Read( m_mModule.ui64Base + _ui64Rva, _pui8Dst, sSize ), sSize );
	}

	/**
	 * Reads the symbols, imports, and exports of a module (once).
	 *
	 * \param _miModule The module.
	 **/
	void CDisasmNativeSource::Parse( const MX_MODULE_INFO &_miModule ) const {
		if ( _miModule.bParsed || !m_upAccess ) { return; }
		_miModule.bParsed = true;
		if ( !_miModule.bHeaders ) { return; }
		try {
			const CModuleImage miImage( (*m_upAccess), _miModule.mModule );
			std::vector<CDisasmPeImage::MX_EXPORT> & vExports = _miModule.vExports;
			miImage.Symbols( _miModule.hHeaders, _miModule.mModule.ui64Base, _miModule.vSymbols, &_miModule.vImports, &vExports );
			const CSecureWString swsBase = CDisasmPeImage::ModuleBaseName( _miModule.mModule.swsName );
			const CSecureWString swsOrdinal = _DEC_WS_495FDFB3_Ordinal_;
			for ( const auto & eExport : vExports ) {
				const uint64_t ui64Address = _miModule.mModule.ui64Base + eExport.ui64Rva;
				if ( _miModule.mExports.count( ui64Address ) ) { continue; }
				CSecureWString swsName = swsBase;
				swsName.push_back( L'.' );
				if ( eExport.swsName.empty() ) {
					swsName += swsOrdinal;
					swsName += std::to_wstring( eExport.ui32Ordinal );
				}
				else { swsName += eExport.swsName; }
				_miModule.mExports[ui64Address] = swsName;
			}
		}
		catch ( ... ) {
			_miModule.vSymbols.clear();
			_miModule.vImports.clear();
			_miModule.mExports.clear();
			_miModule.vExports.clear();
		}
	}

	/**
	 * Finds the module that holds an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the module, or SIZE_MAX.
	 **/
	size_t CDisasmNativeSource::ModuleAt( uint64_t _ui64Address ) const {
		for ( size_t I = 0; I < m_vModules.size(); ++I ) {
			const MX_MODULE & mModule = m_vModules[I].mModule;
			if ( _ui64Address >= mModule.ui64Base && _ui64Address - mModule.ui64Base < mModule.ui64Size ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Gets the name of an export of any module (Module.Export).
	 *
	 * \param _ui64Address The address.
	 * \param _swsName Receives the name.
	 * \return Returns true if the address is an export.
	 **/
	bool CDisasmNativeSource::ExportName( uint64_t _ui64Address, CSecureWString &_swsName ) const {
		const size_t sModule = ModuleAt( _ui64Address );
		if ( sModule == SIZE_MAX ) { return false; }
		const MX_MODULE_INFO & miModule = m_vModules[sModule];
		Parse( miModule );
		auto aIt = miModule.mExports.find( _ui64Address );
		if ( aIt == miModule.mExports.end() ) { return false; }
		_swsName = aIt->second;
		return true;
	}

	/**
	 * Gets the time in milliseconds.
	 *
	 * \return Returns a steady time.
	 **/
	uint64_t CDisasmNativeSource::NowMs() {
		return uint64_t( std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	}

}	// namespace mx
