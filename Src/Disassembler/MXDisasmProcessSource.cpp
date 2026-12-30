#include "MXDisasmProcessSource.h"
#include "../Emulator/MhsXEmulatorApi.h"
#include "../MemHack/MXProcess.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmArm.h"

#include <algorithm>
#include <map>


namespace mx {

	CDisasmProcessSource::CDisasmProcessSource( CProcess * _ppProcess ) :
		m_ppProcess( _ppProcess ) {
		Refresh();
	}

	// == Functions.
	/**
	 * Gets an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _sSpaceInfo Receives the space.
	 * \return Returns false if _sSpace is invalid.
	 **/
	bool CDisasmProcessSource::Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const {
		if ( _sSpace >= m_vSpaces.size() ) {
			_sSpaceInfo = MX_SPACE();
			return false;
		}
		_sSpaceInfo = m_vSpaces[_sSpace];
		return true;
	}

	/**
	 * Reads bytes from an address space.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes to read.
	 * \return Returns the number of bytes read from the start of the request.
	 **/
	size_t CDisasmProcessSource::Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || !_sSize || _sSpace >= m_vSpaces.size() || !Attached() ) { return 0; }
		const MX_SPACE & sSpace = m_vSpaces[_sSpace];
		if ( !sSpace.Contains( _ui64Address ) ) { return 0; }
		const uint64_t ui64Max = sSpace.Last() - _ui64Address + 1;
		const uint64_t ui64Size = (ui64Max == 0) ? uint64_t( _sSize ) : std::min<uint64_t>( _sSize, ui64Max );
		try {
			return size_t( m_ppProcess->ReadEmulatedMemory( sSpace.ui32Region, _ui64Address, ui64Size, _pui8Dst ) );
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Determines how the bytes of a space can be patched.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns MX_PT_MEMORY if the emulator lets its memory be written.
	 **/
	uint8_t CDisasmProcessSource::PatchTarget( size_t _sSpace ) const {
		try {
			if ( _sSpace < m_vSpaces.size() && Attached() && m_ppProcess->CanWriteEmulatedMemory() ) { return MX_PT_MEMORY; }
		}
		catch ( ... ) {}
		return MX_PT_NONE;
	}

	/**
	 * Writes emulated memory.
	 *
	 * \param _sSpace The index of the space.
	 * \param _ui64Address The address of the first byte.
	 * \param _pui8Src The new bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CDisasmProcessSource::WriteMemory( size_t _sSpace, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || !_sSize || PatchTarget( _sSpace ) != MX_PT_MEMORY ) { return 0; }
		const MX_SPACE & sSpace = m_vSpaces[_sSpace];
		if ( !sSpace.Contains( _ui64Address ) ) { return 0; }
		const uint64_t ui64Max = sSpace.Last() - _ui64Address + 1;
		const uint64_t ui64Size = (ui64Max == 0) ? uint64_t( _sSize ) : std::min<uint64_t>( _sSize, ui64Max );
		try {
			return size_t( m_ppProcess->WriteEmulatedMemory( sSpace.ui32Region, _ui64Address, ui64Size, _pui8Src ) );
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Updates the spaces if the emulator's memory layout changed.
	 *
	 * \return Returns true if the spaces changed.
	 **/
	bool CDisasmProcessSource::Refresh() {
		try {
			if ( !Attached() ) {
				const bool bChanged = !m_vSpaces.empty();
				m_vSpaces.clear();
				m_vProcessors.clear();
				m_bHaveLayout = false;
				return bChanged;
			}
			const uint64_t ui64Layout = m_ppProcess->EmulatorLayout();
			if ( m_bHaveLayout && ui64Layout == m_ui64Layout ) { return false; }
			m_ui64Layout = ui64Layout;
			m_bHaveLayout = true;
			const std::vector<CEmulatorSession::MX_REGION> vRegions = m_ppProcess->EmulatedRegions();
			m_vProcessors = m_ppProcess->EmulatedProcessors();
			m_vSpaces.clear();
			for ( uint32_t I = 0; I < uint32_t( vRegions.size() ); ++I ) {
				const CEmulatorSession::MX_REGION & rRegion = vRegions[I];
				if ( !rRegion.Viewable() ) { continue; }
				MX_SPACE sSpace;
				sSpace.swsName = rRegion.swsName;
				sSpace.ui64First = rRegion.ui64First;
				sSpace.ui64Size = rRegion.Size();
				sSpace.ui32Region = I;
				sSpace.ui32Flags = MX_SF_LIVE | (rRegion.DescribedReadOnly() ? 0 : MX_SF_WRITABLE);
				for ( const auto & pProc : m_vProcessors ) {
					const uint32_t ui32Arch = ArchitectureOf( pProc );
					if ( pProc.ui32Region == I && ui32Arch != MX_DA_UNKNOWN ) {
						sSpace.ui32Architecture = ui32Arch;
						if ( ui32Arch == MX_DA_ARM_A32 ) { sSpace.ui32Model = ModelOf( pProc ); }
						sSpace.ui32Flags |= MX_SF_CODE | MX_SF_CPU_BUS;
						if ( (ui32Arch == MX_DA_2A03 || ui32Arch == MX_DA_6502) && sSpace.ui64First == 0 && sSpace.ui64Size >= 0x10000 ) {
							sSpace.ui64TrustFirst = 0x8000;
							sSpace.ui64TrustEnd = 0x10000;
						}
						break;
					}
				}
				m_vSpaces.push_back( sSpace );
			}
			m_swsName = _DEC_WS_1ADE6B73_Emulated_Process;
			for ( const auto & pProc : m_vProcessors ) {
				if ( ArchitectureOf( pProc ) != MX_DA_UNKNOWN && !pProc.swsName.empty() ) {
					m_swsName = pProc.swsName;
					break;
				}
			}
			return true;
		}
		catch ( ... ) {
			m_vSpaces.clear();
			m_vProcessors.clear();
			m_bHaveLayout = false;
			return true;
		}
	}

	/**
	 * Gets the space a processor sees.
	 *
	 * \param _ui32Processor The processor.
	 * \return Returns the index of the space, or SIZE_MAX if it is not known.
	 **/
	size_t CDisasmProcessSource::ProcessorSpace( uint32_t _ui32Processor ) const {
		if ( _ui32Processor >= m_vProcessors.size() ) { return SIZE_MAX; }
		for ( size_t I = 0; I < m_vSpaces.size(); ++I ) {
			if ( m_vSpaces[I].ui32Region == m_vProcessors[_ui32Processor].ui32Region ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Reads a register of a processor.
	 *
	 * \param _ui32Processor The processor.
	 * \param _pcName The name of the register.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the register was read.
	 **/
	bool CDisasmProcessSource::ReadRegister( uint32_t _ui32Processor, const char * _pcName, uint64_t &_ui64Value ) const {
		_ui64Value = 0;
		if ( !Attached() || _ui32Processor >= m_vProcessors.size() ) { return false; }
		try {
			return m_ppProcess->ReadEmulatedRegister( _ui32Processor, _pcName, _ui64Value );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the instruction a processor is executing (QueryEmulatedInstruction()).
	 *
	 * \param _ui32Processor The processor.
	 * \param _iInstruction Receives the description.
	 * \return Returns true if the emulator described the instruction.
	 **/
	bool CDisasmProcessSource::QueryInstruction( uint32_t _ui32Processor, MX_INSTRUCTION &_iInstruction ) const {
		_iInstruction = MX_INSTRUCTION();
		if ( !Attached() || _ui32Processor >= m_vProcessors.size() ) { return false; }
		try {
			CEmulatorSession::MX_INSTRUCTION iEmu;
			if ( !m_ppProcess->QueryEmulatedInstruction( _ui32Processor, iEmu ) ) { return false; }
			_iInstruction.ui64Address = iEmu.ui64Address;
			_iInstruction.ui64Cycles = iEmu.ui64Cycles;
			if ( iEmu.ui32Flags & MHSX_EIF_MID_INSTRUCTION ) { _iInstruction.ui32Flags |= MX_IF_MID_INSTRUCTION; }
			if ( iEmu.ui32Flags & MHSX_EIF_INTERRUPT ) { _iInstruction.ui32Flags |= MX_IF_INTERRUPT; }
			if ( iEmu.ui32Flags & MHSX_EIF_RESET ) { _iInstruction.ui32Flags |= MX_IF_RESET; }
			if ( iEmu.ui32Flags & MHSX_EIF_HALTED ) { _iInstruction.ui32Flags |= MX_IF_HALTED; }
			if ( iEmu.ui32Flags & MHSX_EIF_STALLED ) { _iInstruction.ui32Flags |= MX_IF_STALLED; }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Determines whether the process is still in emulation mode.
	 *
	 * \return Returns true if emulated memory can be read.
	 **/
	bool CDisasmProcessSource::Attached() const {
		return m_ppProcess && m_ppProcess->IsEmulated();
	}

	/**
	 * Determines the instruction set of a processor from its type and name.
	 *
	 * \param _pProcessor The processor.
	 * \return Returns an MX_DIS_ARCHITECTURE value, or MX_DA_UNKNOWN.
	 **/
	uint32_t CDisasmProcessSource::ArchitectureOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor ) {
		try {
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_C1353869_6502 ) ) {
				if ( _pProcessor.swsName.find( CSecureWString( _DEC_WS_1715A604_2A0 ) ) != std::wstring::npos ) { return MX_DA_2A03; }
				return MX_DA_6502;
			}
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_6AA85F24_2A03 ) ) { return MX_DA_2A03; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_9121BB65_R5900 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_CA611CA0_EE ) ) { return MX_DA_R5900; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_BB9BDF36_R3000 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_1CD890CD_R3000A ) ||
				_pProcessor.swsType == CSecureWString( _DEC_WS_9C806D63_IOP ) || _pProcessor.swsType == CSecureWString( _DEC_WS_6894C0F4_MIPS_I ) ) { return MX_DA_MIPS_I; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_B6394D56_VU ) || _pProcessor.swsType == CSecureWString( _DEC_WS_766512AD_VU0 ) || _pProcessor.swsType == CSecureWString( _DEC_WS_0162223B_VU1 ) ) { return MX_DA_PS2_VU; }
			if ( _pProcessor.swsType == CSecureWString( _DEC_WS_7465470D_PICA200 ) ) { return MX_DA_PICA200; }
			if ( ModelOf( _pProcessor ) != UINT32_MAX ) { return MX_DA_ARM_A32; }
		}
		catch ( ... ) {}
		return MX_DA_UNKNOWN;
	}

	/**
	 * Determines the ARM model of a processor from its type.
	 *
	 * \param _pProcessor The processor.
	 * \return Returns a CDisasmArm::MX_MODELS value, or UINT32_MAX if the processor is not an ARM.
	 **/
	uint32_t CDisasmProcessSource::ModelOf( const CEmulatorSession::MX_PROCESSOR &_pProcessor ) {
		try {
			const CSecureWString & swsType = _pProcessor.swsType;
			if ( swsType == CSecureWString( _DEC_WS_0EF93C1E_ARM ) || swsType == CSecureWString( _DEC_WS_2D7458D6_ARM11 ) || swsType == CSecureWString( _DEC_WS_C8201BF7_ARM11MPCore ) ||
				swsType == CSecureWString( _DEC_WS_660579AE_ARMv6K ) ) { return CDisasmArm::MX_AM_ARMV6K; }
			if ( swsType == CSecureWString( _DEC_WS_7706A3DA_ARM9 ) || swsType == CSecureWString( _DEC_WS_1BB2193C_ARM946E_S ) || swsType == CSecureWString( _DEC_WS_2AA061C3_ARMv5TE ) ) { return CDisasmArm::MX_AM_ARMV5TE; }
			if ( swsType == CSecureWString( _DEC_WS_90BE8EDD_ARM7 ) || swsType == CSecureWString( _DEC_WS_EDB3ED35_ARM7TDMI ) || swsType == CSecureWString( _DEC_WS_D93B16D9_ARMv4T ) ) { return CDisasmArm::MX_AM_ARMV4T; }
		}
		catch ( ... ) {}
		return UINT32_MAX;
	}


	// == CDisasmMhsProcessAccess.
	/**
	 * Determines whether the process can still be read.
	 *
	 * \return Returns true if a process is open for reading and is not viewed through an emulator.
	 **/
	bool CDisasmMhsProcessAccess::Attached() const {
		return m_ppProcess && m_ppProcess->ProcIsOpened() && m_ppProcess->Readable() && !m_ppProcess->IsEmulated();
	}

	/**
	 * Gets the ID of the process.
	 *
	 * \return Returns the ID.
	 **/
	uint32_t CDisasmMhsProcessAccess::ProcessId() const {
		return m_ppProcess ? uint32_t( m_ppProcess->ProcId() ) : 0;
	}

	/**
	 * Determines whether the process is 32-bit.
	 *
	 * \return Returns true for a 32-bit process.
	 **/
	bool CDisasmMhsProcessAccess::Is32Bit() const {
		return m_ppProcess && m_ppProcess->Is32Bit();
	}

	/**
	 * Gets the name of the process (its file name).
	 *
	 * \return Returns the name.
	 **/
	CSecureWString CDisasmMhsProcessAccess::Name() const {
		CSecureWString swsRet;
		if ( !m_ppProcess ) { return swsRet; }
		try {
			const CSecureWString swsPath = m_ppProcess->QueryProcessImageName();
			for ( wchar_t wcC : swsPath ) {
				if ( wcC == L'\\' || wcC == L'/' ) { swsRet.clear(); }
				else { swsRet.push_back( wcC ); }
			}
		}
		catch ( ... ) { swsRet.clear(); }
		return swsRet;
	}

	/**
	 * Gets the address of the main module (the EXE).
	 *
	 * \return Returns the address, or 0 if it is not known.
	 **/
	uint64_t CDisasmMhsProcessAccess::MainModuleBase() const {
		return m_ppProcess ? m_ppProcess->GetMainModuleBase_PEB() : 0;
	}

	/**
	 * Lists the loaded modules.
	 *
	 * \param _vModules Receives the modules.
	 * \return Returns false if the modules could not be listed.
	 **/
	bool CDisasmMhsProcessAccess::Modules( std::vector<CDisasmNativeSource::MX_MODULE> &_vModules ) const {
		_vModules.clear();
		if ( !Attached() ) { return false; }
		try {
			std::map<CProcess::MX_ADDRESS_RANGE, MODULEENTRY32W> mModules;
			if ( !CProcess::GatherStaticAddressRangesByPid( m_ppProcess->ProcId(), mModules ) ) { return false; }
			for ( const auto & mEntry : mModules ) {
				CDisasmNativeSource::MX_MODULE mModule;
				mModule.ui64Base = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(mEntry.second.modBaseAddr));
				mModule.ui64Size = mEntry.second.modBaseSize;
				mModule.swsName = mEntry.second.szModule;
				mModule.swsPath = mEntry.second.szExePath;
				_vModules.push_back( mModule );
			}
			return true;
		}
		catch ( ... ) {
			_vModules.clear();
			return false;
		}
	}

	/**
	 * Reads memory.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes read from the start (fewer at the first page that cannot be read).
	 **/
	size_t CDisasmMhsProcessAccess::Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst || !_sSize || !Attached() ) { return 0; }
		try {
			SIZE_T stRead = 0;
			if ( m_ppProcess->ReadProcessMemory( _ui64Address, _pui8Dst, _sSize, &stRead ) && stRead == _sSize ) { return _sSize; }
			std::vector<uint8_t> vAvail( _sSize );
			if ( !m_ppProcess->ReadWithAvailability( _ui64Address, _pui8Dst, _sSize, vAvail.data() ) ) { return 0; }
			size_t sGot = 0;
			while ( sGot < _sSize && vAvail[sGot] ) { ++sGot; }
			return sGot;
		}
		catch ( ... ) { return 0; }
	}

	/**
	 * Determines whether memory can be written.
	 *
	 * \return Returns true if the process is open.
	 **/
	bool CDisasmMhsProcessAccess::Writable() const {
		return Attached();
	}

	/**
	 * Writes memory, making read-only pages writable for the moment.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Src The bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of bytes written from the start.
	 **/
	size_t CDisasmMhsProcessAccess::Write( uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) {
		if ( !_pui8Src || !_sSize || !Attached() ) { return 0; }
		try {
			std::vector<CProcess::MX_PROT_RANGE> vOld;
			const bool bProtected = m_ppProcess->SetWriteableRanges( _ui64Address, _sSize, vOld );
			SIZE_T stWritten = 0;
			const bool bOk = m_ppProcess->WriteProcessMemory( _ui64Address, _pui8Src, _sSize, &stWritten );
			if ( bProtected ) { m_ppProcess->RestoreProtectRanges( vOld ); }
			return bOk ? size_t( std::min<SIZE_T>( stWritten, _sSize ) ) : 0;
		}
		catch ( ... ) { return 0; }
	}

}	// namespace mx
