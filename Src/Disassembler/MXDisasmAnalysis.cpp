#include "MXDisasmAnalysis.h"

#include <algorithm>
#include <deque>


namespace mx {

	// == Functions.
	/**
	 * Analyzes a snapshot.
	 *
	 * \param _dbDecoder The decoder of the instruction set.
	 * \param _iInput The snapshot, entry points, and overrides (moved into the analysis).
	 * \return Returns false if the snapshot is too large or memory ran out (the analysis is then empty).
	 **/
	bool CDisasmAnalysis::Analyze( const CDisassemblerBase &_dbDecoder, MX_INPUT &&_iInput ) {
		Clear();
		try {
			m_iInput = std::move( _iInput );
			std::sort( m_iInput.vNoFollow.begin(), m_iInput.vNoFollow.end() );
			if ( !m_iInput.ui8PointerBytes || m_iInput.ui8PointerBytes > 8 ) { m_iInput.ui8PointerBytes = 2; }
			if ( m_iInput.vBytes.size() > MX_AV_MAX_SIZE ) {
				m_iInput = MX_INPUT();
				return false;
			}
			m_iInput.vReadable.resize( m_iInput.vBytes.size(), 0 );
			if ( m_iInput.vBytes.size() && m_iInput.ui64Base + (m_iInput.vBytes.size() - 1) < m_iInput.ui64Base ) {
				m_iInput = MX_INPUT();
				return false;
			}
			for ( const auto & eEntry : m_iInput.vEntries ) {
				if ( eEntry.ui8Kind != MX_EK_OTHER ) { m_vNamedEntries.push_back( eEntry ); }
				if ( eEntry.ui64Vector != UINT64_MAX ) { m_vVectors.push_back( eEntry ); }
			}
			std::stable_sort( m_vNamedEntries.begin(), m_vNamedEntries.end(), []( const MX_ENTRY &_eL, const MX_ENTRY &_eR ) { return _eL.ui64Address < _eR.ui64Address; } );
			std::stable_sort( m_vVectors.begin(), m_vVectors.end(), []( const MX_ENTRY &_eL, const MX_ENTRY &_eR ) { return _eL.ui64Vector < _eR.ui64Vector; } );
			m_vNoReturn = m_iInput.vNoReturn;
			std::sort( m_vNoReturn.begin(), m_vNoReturn.end() );
			m_vNoReturn.erase( std::unique( m_vNoReturn.begin(), m_vNoReturn.end() ), m_vNoReturn.end() );
			const bool bModes = (_dbDecoder.IsaInfo().ui32Flags & MX_DIF_INTERWORKING) != 0;
			for ( uint32_t P = 0; P < 4; ++P ) {
				ResetFound();
				if ( bModes ) { m_vAlternate.assign( (m_iInput.vBytes.size() + 63) / 64, 0 ); }
				Traverse( _dbDecoder );
				std::stable_sort( m_vXrefs.begin(), m_vXrefs.end(), []( const MX_XREF &_xL, const MX_XREF &_xR ) {
					return _xL.ui64To < _xR.ui64To || (_xL.ui64To == _xR.ui64To && _xL.ui64From < _xR.ui64From);
				} );
				m_vXrefs.erase( std::unique( m_vXrefs.begin(), m_vXrefs.end(), []( const MX_XREF &_xL, const MX_XREF &_xR ) {
					return _xL.ui64To == _xR.ui64To && _xL.ui64From == _xR.ui64From && _xL.ui8Kind == _xR.ui8Kind;
				} ), m_vXrefs.end() );
				m_vXrefsFrom.resize( m_vXrefs.size() );
				for ( size_t I = 0; I < m_vXrefsFrom.size(); ++I ) { m_vXrefsFrom[I] = uint32_t( I ); }
				std::stable_sort( m_vXrefsFrom.begin(), m_vXrefsFrom.end(), [this]( uint32_t _ui32L, uint32_t _ui32R ) {
					return m_vXrefs[_ui32L].ui64From < m_vXrefs[_ui32R].ui64From;
				} );
				BuildFunctions( _dbDecoder );
				if ( P == 3 || !FindNoReturn( _dbDecoder ) ) { break; }
			}
			for ( auto & fFunc : m_vFunctions ) {
				if ( NoReturn( fFunc.ui64Start ) ) { fFunc.bNoReturn = true; }
			}
			FindThunks( _dbDecoder );
			FindStrings();
			return true;
		}
		catch ( ... ) {
			Clear();
			return false;
		}
	}

	/**
	 * Forgets the snapshot and everything found in it.
	 **/
	void CDisasmAnalysis::Clear() {
		m_iInput = MX_INPUT();
		m_vFlags.clear();
		m_vAlternate.clear();
		m_vXrefs.clear();
		m_vXrefsFrom.clear();
		m_vFunctions.clear();
		m_vChunks.clear();
		m_vNamedEntries.clear();
		m_vVectors.clear();
		m_vNoReturn.clear();
		m_vTables.clear();
		m_vTableJumps.clear();
		m_vStrings.clear();
		m_vTailCalls.clear();
		m_sStats = MX_STATS();
	}

	/**
	 * Determines whether a function, or a pointer to one, never returns.
	 *
	 * \param _ui64Address The address of the function or of the pointer.
	 * \return Returns true if calls to it never return.
	 **/
	bool CDisasmAnalysis::NoReturn( uint64_t _ui64Address ) const {
		return std::binary_search( m_vNoReturn.begin(), m_vNoReturn.end(), _ui64Address );
	}

	/**
	 * Finds the jump table that holds an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the table, or nullptr.
	 **/
	const CDisasmAnalysis::MX_JUMP_TABLE * CDisasmAnalysis::TableAt( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vTables.begin(), m_vTables.end(), _ui64Address, []( uint64_t _ui64A, const MX_JUMP_TABLE &_jtT ) { return _ui64A < _jtT.ui64Table; } );
		if ( aIt == m_vTables.begin() ) { return nullptr; }
		--aIt;
		if ( !aIt->bCode && _ui64Address - aIt->ui64Table < TableBytes( (*aIt) ) ) { return &(*aIt); }
		return nullptr;
	}

	/**
	 * Finds the jump table used by a jump.
	 *
	 * \param _ui64Jump The address of the jump.
	 * \return Returns the table, or nullptr.
	 **/
	const CDisasmAnalysis::MX_JUMP_TABLE * CDisasmAnalysis::TableOfJump( uint64_t _ui64Jump ) const {
		auto aIt = std::lower_bound( m_vTableJumps.begin(), m_vTableJumps.end(), _ui64Jump, []( const std::pair<uint64_t, uint32_t> &_pL, uint64_t _ui64A ) { return _pL.first < _ui64A; } );
		if ( aIt == m_vTableJumps.end() || aIt->first != _ui64Jump || aIt->second >= m_vTables.size() ) { return nullptr; }
		return &m_vTables[aIt->second];
	}

	/**
	 * Reads an entry of a jump table and makes its target.
	 *
	 * \param _jtTable The table.
	 * \param _ui32Index The index of the entry.
	 * \param _ui64Target Receives the target.
	 * \return Returns true if the entry could be read.
	 **/
	bool CDisasmAnalysis::TableTarget( const MX_JUMP_TABLE &_jtTable, uint32_t _ui32Index, uint64_t &_ui64Target ) const {
		uint32_t ui32Mode = 0;
		return TableTarget( _jtTable, _ui32Index, _ui64Target, ui32Mode );
	}

	/**
	 * Gets the target of an entry of a jump table and the state it runs in.
	 *
	 * \param _jtTable The table.
	 * \param _ui32Index The index of the entry.
	 * \param _ui64Target Receives the target.
	 * \param _ui32Mode Receives the MX_DIS_MODE of the target (MX_DM_THUMB for Thumb code).
	 * \return Returns true if the entry could be read.
	 **/
	bool CDisasmAnalysis::TableTarget( const MX_JUMP_TABLE &_jtTable, uint32_t _ui32Index, uint64_t &_ui64Target, uint32_t &_ui32Mode ) const {
		_ui64Target = 0;
		_ui32Mode = ModeAt( _jtTable.ui64Jump );
		const uint32_t ui32Bytes = _jtTable.ui8EntryBytes;
		if ( !ui32Bytes || ui32Bytes > 8 ) { return false; }
		if ( _jtTable.bCode ) {
			_ui64Target = _jtTable.ui64Table + uint64_t( _ui32Index ) * ui32Bytes;
			return Readable( _ui64Target );
		}
		uint8_t ui8Bytes[8] = {};
		if ( Read( _jtTable.ui64Table + uint64_t( _ui32Index ) * ui32Bytes, ui8Bytes, ui32Bytes ) != ui32Bytes ) { return false; }
		uint64_t ui64V = 0;
		for ( uint32_t I = ui32Bytes; I--; ) { ui64V = (ui64V << 8) | ui8Bytes[I]; }
		if ( _jtTable.bSigned && ui32Bytes < 8 && (ui64V >> (ui32Bytes * 8 - 1)) ) { ui64V |= ~uint64_t( 0 ) << (ui32Bytes * 8); }
		_ui64Target = _jtTable.ui64Base + ui64V;
		if ( m_iInput.ui8PointerBytes < 8 ) { _ui64Target &= (uint64_t( 1 ) << (m_iInput.ui8PointerBytes * 8)) - 1; }
		if ( m_iInput.pHelper ) {
			m_iInput.pHelper->CodeAddress( _ui64Target, _ui32Mode );
			if ( _jtTable.bKeepMode ) { _ui32Mode = ModeAt( _jtTable.ui64Jump ); }
		}
		return true;
	}

	/**
	 * Forgets what traversal found, keeping the input and the readable bytes.
	 **/
	void CDisasmAnalysis::ResetFound() {
		m_vFlags.assign( m_iInput.vBytes.size(), 0 );
		const uint64_t ui64NoReturn = m_sStats.ui64NoReturn;
		m_sStats = MX_STATS();
		m_sStats.ui64NoReturn = ui64NoReturn;
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( m_iInput.vReadable[I] ) {
				m_vFlags[I] = MX_F_READABLE;
				++m_sStats.ui64Readable;
			}
		}
		m_vXrefs.clear();
		m_vXrefsFrom.clear();
		m_vFunctions.clear();
		m_vChunks.clear();
		m_vTables.clear();
		m_vTableJumps.clear();
		m_vStrings.clear();
		m_vTailCalls.clear();
	}

	/**
	 * Adds a jump table found by traversal: marks its bytes as data, adds its cross references, and gets its targets.
	 *
	 * \param _jtTable The table (ui32Count is set to the number of entries accepted).
	 * \param _vTargets Receives the targets.
	 * \return Returns true if the table has at least one entry.
	 **/
	bool CDisasmAnalysis::AddTable( MX_JUMP_TABLE &_jtTable, std::vector<uint64_t> &_vTargets ) {
		_vTargets.clear();
		if ( !_jtTable.ui8EntryBytes || _jtTable.ui8EntryBytes > 8 || !Contains( _jtTable.ui64Table ) ) { return false; }
		if ( _jtTable.ui32Count > MX_AV_MAX_CASES ) { return false; }
		for ( const auto & jtOld : m_vTables ) {
			if ( jtOld.ui64Jump == _jtTable.ui64Jump ) { return false; }
		}
		const bool bKnown = _jtTable.ui32Count != 0;
		const uint32_t ui32Max = bKnown ? _jtTable.ui32Count : uint32_t( 1024 );
		uint32_t ui32Count = 0;
		for ( uint32_t I = 0; I < ui32Max; ++I ) {
			const uint64_t ui64Entry = _jtTable.ui64Table + uint64_t( I ) * _jtTable.ui8EntryBytes;
			bool bOk = true;
			if ( _jtTable.bCode ) {
				uint64_t ui64Target = 0;
				for ( uint32_t J = 0; J < _jtTable.ui8EntryBytes && bOk; ++J ) {
					const uint8_t ui8F = Flags( ui64Entry + J );
					if ( !(ui8F & MX_F_READABLE) || (ui8F & (MX_F_DATA | MX_F_POINTER)) || (J && (ui8F & MX_F_CODE_START)) ) { bOk = false; }
				}
				if ( !bOk || !TableTarget( _jtTable, I, ui64Target ) ) { break; }
				_vTargets.push_back( ui64Target );
				++ui32Count;
				continue;
			}
			for ( uint32_t J = 0; J < _jtTable.ui8EntryBytes && bOk; ++J ) {
				const uint8_t ui8F = Flags( ui64Entry + J );
				if ( !(ui8F & MX_F_READABLE) || (ui8F & (MX_F_CODE_START | MX_F_CODE | MX_F_POINTER)) ) { bOk = false; }
				if ( !bKnown && I && (ui8F & MX_F_LABEL) ) { bOk = false; }
			}
			uint64_t ui64Target = 0;
			if ( bOk ) { bOk = TableTarget( _jtTable, I, ui64Target ); }
			if ( bOk ) {
				const uint8_t ui8F = Flags( ui64Target );
				bOk = (ui8F & MX_F_READABLE) && !(ui8F & (MX_F_CODE | MX_F_DATA | MX_F_POINTER));
				if ( ui64Target >= _jtTable.ui64Table && ui64Target - _jtTable.ui64Table < uint64_t( ui32Max ) * _jtTable.ui8EntryBytes ) { bOk = false; }
			}
			if ( !bOk ) { break; }
			_vTargets.push_back( ui64Target );
			++ui32Count;
		}
		if ( !ui32Count ) {
			_vTargets.clear();
			return false;
		}
		_jtTable.ui32Count = ui32Count;
		const uint64_t ui64Bytes = TableBytes( _jtTable );
		if ( _jtTable.bCode ) {
			m_vTables.push_back( _jtTable );
			++m_sStats.ui64Tables;
			return true;
		}
		for ( uint64_t I = 0; I < ui64Bytes; ++I ) { AddFlag( _jtTable.ui64Table + I, MX_F_DATA ); }
		AddFlag( _jtTable.ui64Table, MX_F_LABEL );
		MX_XREF xRef;
		xRef.ui64From = _jtTable.ui64Jump;
		xRef.ui64To = _jtTable.ui64Table;
		xRef.ui8Kind = MX_XK_READ;
		xRef.ui8Size = _jtTable.ui8EntryBytes;
		xRef.bIndexed = true;
		m_vXrefs.push_back( xRef );
		if ( _jtTable.ui64IndexTable && _jtTable.ui32IndexCount && _jtTable.ui32IndexCount <= MX_AV_MAX_CASES ) {
			for ( uint32_t I = 0; I < _jtTable.ui32IndexCount; ++I ) {
				if ( !(Flags( _jtTable.ui64IndexTable + I ) & (MX_F_CODE_START | MX_F_CODE)) ) { AddFlag( _jtTable.ui64IndexTable + I, MX_F_DATA ); }
			}
			AddFlag( _jtTable.ui64IndexTable, MX_F_LABEL );
			xRef.ui64To = _jtTable.ui64IndexTable;
			xRef.ui8Size = 1;
			m_vXrefs.push_back( xRef );
		}
		else {
			_jtTable.ui64IndexTable = 0;
			_jtTable.ui32IndexCount = 0;
		}
		m_vTables.push_back( _jtTable );
		++m_sStats.ui64Tables;
		std::sort( _vTargets.begin(), _vTargets.end() );
		_vTargets.erase( std::unique( _vTargets.begin(), _vTargets.end() ), _vTargets.end() );
		return true;
	}

	/**
	 * Reads a code pointer (little-endian, PointerBytes() long) from the snapshot.
	 *
	 * \param _ui64Address The address of the pointer.
	 * \param _ui64Value Receives the pointer.
	 * \return Returns true if every byte of the pointer could be read.
	 **/
	bool CDisasmAnalysis::ReadPointer( uint64_t _ui64Address, uint64_t &_ui64Value ) const {
		uint8_t ui8Bytes[8] = {};
		_ui64Value = 0;
		const size_t sBytes = std::min<size_t>( m_iInput.ui8PointerBytes, 8 );
		if ( Read( _ui64Address, ui8Bytes, sBytes ) != sBytes ) { return false; }
		for ( size_t I = sBytes; I--; ) { _ui64Value = (_ui64Value << 8) | ui8Bytes[I]; }
		return true;
	}

	/**
	 * Determines whether two inputs would give the same analysis (every field is equal).
	 *
	 * \param _iA One input.
	 * \param _iB The other input.
	 * \return Returns true if the inputs are the same.
	 **/
	bool CDisasmAnalysis::SameInput( const MX_INPUT &_iA, const MX_INPUT &_iB ) {
		if ( _iA.ui64Base != _iB.ui64Base || _iA.pHelper != _iB.pHelper || _iA.ui64TrustFirst != _iB.ui64TrustFirst || _iA.ui64TrustEnd != _iB.ui64TrustEnd ||
			_iA.ui32Accept != _iB.ui32Accept || _iA.ui8PointerBytes != _iB.ui8PointerBytes || _iA.ui8Strings != _iB.ui8Strings || _iA.ui8MinString != _iB.ui8MinString ) { return false; }
		if ( _iA.vEntries.size() != _iB.vEntries.size() ) { return false; }
		for ( size_t I = 0; I < _iA.vEntries.size(); ++I ) {
			const MX_ENTRY & eA = _iA.vEntries[I];
			const MX_ENTRY & eB = _iB.vEntries[I];
			if ( eA.ui64Address != eB.ui64Address || eA.ui64Vector != eB.ui64Vector || eA.ui8Kind != eB.ui8Kind || eA.ui32Mode != eB.ui32Mode ) { return false; }
		}
		return _iA.mOverrides == _iB.mOverrides && _iA.vPointers == _iB.vPointers && _iA.vNoReturn == _iB.vNoReturn && _iA.vExecuted == _iB.vExecuted &&
			_iA.vData == _iB.vData && _iA.vNoFollow == _iB.vNoFollow && _iA.vReadable == _iB.vReadable && _iA.vBytes == _iB.vBytes;
	}

	/**
	 * Replaces the bytes of the snapshot if none of the changes can change the analysis (no byte of an instruction and no
	 *	trusted pointer changed, and the same bytes are readable).
	 *
	 * \param _vBytes The new bytes.
	 * \param _vReadable The readability of the new bytes.
	 * \return Returns true if the bytes were replaced; false means the snapshot must be analyzed again.
	 **/
	bool CDisasmAnalysis::PatchBytes( const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vReadable ) {
		if ( _vBytes.size() != m_iInput.vBytes.size() || _vReadable.size() != m_iInput.vReadable.size() || _vBytes.size() != m_vFlags.size() ) { return false; }
		for ( size_t I = 0; I < _vBytes.size(); ++I ) {
			if ( (_vReadable[I] != 0) != (m_iInput.vReadable[I] != 0) ) { return false; }
			if ( _vBytes[I] == m_iInput.vBytes[I] ) { continue; }
			if ( m_vFlags[I] & (MX_F_CODE_START | MX_F_CODE | MX_F_POINTER) ) { return false; }
			const uint64_t ui64Addr = Base() + I;
			if ( TableAt( ui64Addr ) ) { return false; }
			if ( ui64Addr >= m_iInput.ui64TrustFirst && ui64Addr < m_iInput.ui64TrustEnd ) { return false; }
			for ( size_t J = 1; J < m_iInput.ui8PointerBytes && J <= I; ++J ) {
				if ( m_vFlags[I-J] & MX_F_POINTER ) { return false; }
			}
		}
		try {
			m_iInput.vBytes = _vBytes;
		}
		catch ( ... ) { return false; }
		return true;
	}

	/**
	 * Replaces the bytes of the snapshot where one range changed and decodes the instructions in that range again, without
	 *	analyzing again: references made by the changed instructions are not updated.  Nothing changes, and false is returned, when
	 *	only a new analysis can be right: the new instructions reach past the end of the code, jump or call somewhere that is not
	 *	already an instruction, or cover the start of a function, a label, a pointer, a table, or a string.
	 *
	 * \param _dbDecoder The decoder.
	 * \param _vBytes The new bytes (the snapshot with the range changed).
	 * \param _vReadable The readability of the new bytes.
	 * \param _ui64Address The first address that changed.
	 * \param _ui64Size The number of bytes that changed.
	 * \return Returns true if the snapshot was updated.
	 **/
	bool CDisasmAnalysis::PatchCode( const CDisassemblerBase &_dbDecoder, const std::vector<uint8_t> &_vBytes, const std::vector<uint8_t> &_vReadable,
		uint64_t _ui64Address, uint64_t _ui64Size ) {
		const size_t sTotal = m_iInput.vBytes.size();
		if ( _vBytes.size() != sTotal || _vReadable.size() != m_iInput.vReadable.size() || sTotal != m_vFlags.size() || !_ui64Size ) { return false; }
		if ( _ui64Address < Base() || _ui64Address - Base() >= sTotal || _ui64Size > sTotal - (_ui64Address - Base()) ) { return false; }
		const size_t sLo = size_t( _ui64Address - Base() ), sHi = sLo + size_t( _ui64Size );
		for ( size_t I = 0; I < sTotal; ++I ) {
			if ( (_vReadable[I] != 0) != (m_iInput.vReadable[I] != 0) ) { return false; }
			if ( (I < sLo || I >= sHi) && _vBytes[I] != m_iInput.vBytes[I] ) { return false; }
		}
		bool bAnyCode = false;
		for ( size_t I = sLo; I < sHi; ++I ) { bAnyCode = bAnyCode || (m_vFlags[I] & (MX_F_CODE_START | MX_F_CODE)); }
		if ( !bAnyCode ) { return PatchBytes( _vBytes, _vReadable ); }
		for ( size_t I = sLo; I < sHi; ++I ) {
			if ( !(m_vFlags[I] & (MX_F_CODE_START | MX_F_CODE)) ) { return false; }
		}
		size_t sStart = sLo;
		while ( sStart > 0 && !(m_vFlags[sStart] & MX_F_CODE_START) && (m_vFlags[sStart] & MX_F_CODE) ) { --sStart; }
		if ( !(m_vFlags[sStart] & MX_F_CODE_START) ) { return false; }
		std::vector<uint8_t> vOld( m_iInput.vBytes.begin() + sLo, m_iInput.vBytes.begin() + sHi );
		std::copy( _vBytes.begin() + sLo, _vBytes.begin() + sHi, m_iInput.vBytes.begin() + sLo );
		auto fRollback = [&]() {
			std::copy( vOld.begin(), vOld.end(), m_iInput.vBytes.begin() + sLo );
			return false;
		};
		std::vector<std::pair<size_t, size_t>> vNew;
		size_t sPos = sStart;
		while ( true ) {
			if ( sPos >= sTotal ) { return fRollback(); }
			MX_DIS_INSTRUCTION diInstr;
			Decode( _dbDecoder, Base() + sPos, MX_DDL_INFO, diInstr );
			if ( !diInstr.ui8Size || (!diInstr.Valid() && diInstr.ui32Errors != MX_DER_NOT_ACCEPTED) || sPos + diInstr.ui8Size > sTotal ) { return fRollback(); }
			for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
				const uint64_t ui64Target = diInstr.ui64Targets[I];
				if ( ui64Target < Base() || ui64Target - Base() >= sTotal ) { continue; }
				const size_t sTarget = size_t( ui64Target - Base() );
				const bool bInside = sTarget >= sStart && sTarget < std::max( sHi, sPos + diInstr.ui8Size );
				if ( !bInside && !(m_vFlags[sTarget] & MX_F_CODE_START) ) { return fRollback(); }
			}
			vNew.emplace_back( sPos, size_t( diInstr.ui8Size ) );
			sPos += diInstr.ui8Size;
			if ( sPos >= sHi ) {
				if ( sPos < sTotal && (m_vFlags[sPos] & MX_F_CODE_START) ) { break; }
				const bool bEnds = diInstr.ui8Flow == MX_DFL_JUMP || diInstr.ui8Flow == MX_DFL_RETURN || diInstr.ui8Flow == MX_DFL_RETURN_INTERRUPT ||
					diInstr.ui8Flow == MX_DFL_HALT || diInstr.ui8Flow == MX_DFL_EXCEPTION;
				if ( (sPos >= sTotal || !(m_vFlags[sPos] & (MX_F_CODE_START | MX_F_CODE))) && bEnds ) { break; }
				if ( sPos - sHi > 32 || sPos >= sTotal || !(m_vFlags[sPos] & MX_F_CODE) ) { return fRollback(); }
			}
		}
		for ( size_t I = sStart; I < sPos; ++I ) {
			if ( !(m_vFlags[I] & (MX_F_CODE_START | MX_F_CODE)) ) { return fRollback(); }
		}
		for ( const auto & pInstr : vNew ) {
			for ( size_t I = pInstr.first + 1; I < pInstr.first + pInstr.second; ++I ) {
				if ( m_vFlags[I] & (MX_F_FUNCTION | MX_F_ENTRY | MX_F_LABEL | MX_F_POINTER | MX_F_DATA) ) { return fRollback(); }
				const uint64_t ui64Addr = Base() + I;
				if ( (m_vFlags[I] & MX_F_CODE_START) && (TableAt( ui64Addr ) || StringAt( ui64Addr )) ) { return fRollback(); }
			}
		}
		try {
			for ( size_t I = sStart; I < sPos; ++I ) { m_vFlags[I] = uint8_t( m_vFlags[I] & ~uint32_t( MX_F_CODE_START | MX_F_CODE ) ); }
			for ( const auto & pInstr : vNew ) {
				m_vFlags[pInstr.first] = uint8_t( m_vFlags[pInstr.first] | MX_F_CODE_START );
				for ( size_t I = pInstr.first + 1; I < pInstr.first + pInstr.second; ++I ) { m_vFlags[I] = uint8_t( m_vFlags[I] | MX_F_CODE ); }
			}
		}
		catch ( ... ) { return fRollback(); }
		return true;
	}

	/**
	 * Reads bytes from the snapshot.
	 *
	 * \param _ui64Address The first address.
	 * \param _pui8Dst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns the number of readable bytes copied from the start.
	 **/
	size_t CDisasmAnalysis::Read( uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const {
		if ( !_pui8Dst ) { return 0; }
		size_t sDone = 0;
		while ( sDone < _sSize ) {
			const uint64_t ui64Addr = _ui64Address + sDone;
			if ( ui64Addr < _ui64Address || !Readable( ui64Addr ) ) { break; }
			_pui8Dst[sDone] = m_iInput.vBytes[size_t( ui64Addr - Base() )];
			++sDone;
		}
		return sDone;
	}

	/**
	 * Decodes the instruction at an address of the snapshot.
	 *
	 * \param _dbDecoder The decoder.
	 * \param _ui64Address The address.
	 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
	 * \param _diInstruction Receives the instruction.
	 * \return Returns true if the instruction was decoded without errors.
	 **/
	bool CDisasmAnalysis::Decode( const CDisassemblerBase &_dbDecoder, uint64_t _ui64Address, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction ) const {
		uint8_t ui8Bytes[MX_DL_MAX_BYTES];
		const size_t sMax = std::min<size_t>( _dbDecoder.MaxBytes(), MX_DL_MAX_BYTES );
		const size_t sGot = Read( _ui64Address, ui8Bytes, sMax );
		MX_DIS_CONTEXT dcContext;
		dcContext.ui64Address = _ui64Address;
		dcContext.ui32Mode = ModeAt( _ui64Address );
		return _dbDecoder.Decode( ui8Bytes, sGot, dcContext, _ui8Level, _diInstruction );
	}

	/**
	 * Decodes the instruction at an address for following control flow through delay slots: a branch with delay slots is made to
	 *	continue to its slot, and the last instruction of the slot takes the branch's flow (its destinations, condition, and
	 *	fall-through), so walking instruction by instruction visits the slot as part of the branch.
	 *
	 * \param _dbDecoder The decoder.
	 * \param _ui64Address The address.
	 * \param _ui8Level The MX_DIS_DECODE_LEVEL.
	 * \param _diInstruction Receives the instruction.
	 * \param _ui64FlowFrom Receives the address of the instruction whose flow _diInstruction has (the branch, for a delay slot).
	 * \return Returns true if the instruction was decoded without errors.
	 **/
	bool CDisasmAnalysis::DecodeFlow( const CDisassemblerBase &_dbDecoder, uint64_t _ui64Address, uint8_t _ui8Level, MX_DIS_INSTRUCTION &_diInstruction,
		uint64_t &_ui64FlowFrom ) const {
		const bool bRet = Decode( _dbDecoder, _ui64Address, _ui8Level, _diInstruction );
		_ui64FlowFrom = _ui64Address;
		if ( !_diInstruction.ui8Size || !_dbDecoder.IsaInfo().ui8DelaySlots ) { return bRet; }
		if ( _diInstruction.ui8DelaySlots && _diInstruction.ui8Flow != MX_DFL_NONE ) {
			_diInstruction.ui8Flow = MX_DFL_NONE;
			_diInstruction.ui8Condition = MX_DC_ALWAYS;
			_diInstruction.ui8TargetCount = 0;
			_diInstruction.ui32FlowFlags = MX_DFF_FALLS_THROUGH;
			_diInstruction.ui8DelaySlots = 0;
			return bRet;
		}
		const uint64_t ui64Size = _diInstruction.ui8Size;
		if ( _ui64Address < ui64Size || (Flags( _ui64Address ) & MX_F_FUNCTION) ) { return bRet; }
		const uint64_t ui64Prev = _ui64Address - ui64Size;
		if ( !(Flags( ui64Prev ) & MX_F_CODE_START) ) { return bRet; }
		MX_DIS_INSTRUCTION diBranch;
		Decode( _dbDecoder, ui64Prev, _ui8Level, diBranch );
		if ( diBranch.ui8DelaySlots != 1 || diBranch.ui8Flow == MX_DFL_NONE || diBranch.ui64NextAddress != _ui64Address ) { return bRet; }
		_diInstruction.ui8Flow = diBranch.ui8Flow;
		_diInstruction.ui8Condition = diBranch.ui8Condition;
		_diInstruction.ui8RawCondition = diBranch.ui8RawCondition;
		_diInstruction.ui32FlowFlags = diBranch.ui32FlowFlags;
		_diInstruction.ui8TargetCount = diBranch.ui8TargetCount;
		for ( uint8_t I = 0; I < MX_DL_MAX_TARGETS; ++I ) { _diInstruction.ui64Targets[I] = diBranch.ui64Targets[I]; }
		_diInstruction.ui64TableAddress = diBranch.ui64TableAddress;
		_ui64FlowFrom = ui64Prev;
		return bRet;
	}

	/**
	 * Gets the cross references to an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the range [first, second) of indices into Xrefs().
	 **/
	std::pair<size_t, size_t> CDisasmAnalysis::XrefsTo( uint64_t _ui64Address ) const {
		auto aLow = std::lower_bound( m_vXrefs.begin(), m_vXrefs.end(), _ui64Address, []( const MX_XREF &_xL, uint64_t _ui64A ) { return _xL.ui64To < _ui64A; } );
		auto aHigh = std::upper_bound( aLow, m_vXrefs.end(), _ui64Address, []( uint64_t _ui64A, const MX_XREF &_xR ) { return _ui64A < _xR.ui64To; } );
		return { size_t( aLow - m_vXrefs.begin() ), size_t( aHigh - m_vXrefs.begin() ) };
	}

	/**
	 * Gets the cross references from an instruction.
	 *
	 * \param _ui64Address The address of the instruction.
	 * \param _vXrefs Receives the cross references.
	 **/
	void CDisasmAnalysis::XrefsFrom( uint64_t _ui64Address, std::vector<MX_XREF> &_vXrefs ) const {
		_vXrefs.clear();
		auto aLow = std::lower_bound( m_vXrefsFrom.begin(), m_vXrefsFrom.end(), _ui64Address, [this]( uint32_t _ui32L, uint64_t _ui64A ) { return m_vXrefs[_ui32L].ui64From < _ui64A; } );
		for ( ; aLow != m_vXrefsFrom.end() && m_vXrefs[(*aLow)].ui64From == _ui64Address; ++aLow ) {
			_vXrefs.push_back( m_vXrefs[(*aLow)] );
		}
	}

	/**
	 * Finds the function an address belongs to.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the function, or MX_AV_NO_FUNCTION.
	 **/
	uint32_t CDisasmAnalysis::FunctionAt( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vChunks.begin(), m_vChunks.end(), _ui64Address, []( uint64_t _ui64A, const MX_CHUNK &_cR ) { return _ui64A < _cR.ui64Start; } );
		if ( aIt == m_vChunks.begin() ) { return MX_AV_NO_FUNCTION; }
		--aIt;
		return (_ui64Address < aIt->ui64End) ? aIt->ui32Function : uint32_t( MX_AV_NO_FUNCTION );
	}

	/**
	 * Finds the function that starts at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the function, or MX_AV_NO_FUNCTION.
	 **/
	uint32_t CDisasmAnalysis::FunctionStartingAt( uint64_t _ui64Address ) const {
		auto aIt = std::lower_bound( m_vFunctions.begin(), m_vFunctions.end(), _ui64Address, []( const MX_FUNCTION &_fL, uint64_t _ui64A ) { return _fL.ui64Start < _ui64A; } );
		if ( aIt == m_vFunctions.end() || aIt->ui64Start != _ui64Address ) { return MX_AV_NO_FUNCTION; }
		return uint32_t( aIt - m_vFunctions.begin() );
	}

	/**
	 * Gets the kind of entry point at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns an MX_ENTRY_KINDS value (MX_EK_NONE if the address is not an entry point).
	 **/
	uint8_t CDisasmAnalysis::EntryAt( uint64_t _ui64Address ) const {
		auto aIt = std::lower_bound( m_vNamedEntries.begin(), m_vNamedEntries.end(), _ui64Address, []( const MX_ENTRY &_eL, uint64_t _ui64A ) { return _eL.ui64Address < _ui64A; } );
		return (aIt != m_vNamedEntries.end() && aIt->ui64Address == _ui64Address) ? aIt->ui8Kind : uint8_t( MX_EK_NONE );
	}

	/**
	 * Gets the kind of vector at an address.
	 *
	 * \param _ui64Address The address of the vector.
	 * \return Returns an MX_ENTRY_KINDS value (MX_EK_NONE if the address is not a vector).
	 **/
	uint8_t CDisasmAnalysis::VectorAt( uint64_t _ui64Address ) const {
		auto aIt = std::lower_bound( m_vVectors.begin(), m_vVectors.end(), _ui64Address, []( const MX_ENTRY &_eL, uint64_t _ui64A ) { return _eL.ui64Vector < _ui64A; } );
		return (aIt != m_vVectors.end() && aIt->ui64Vector == _ui64Address) ? aIt->ui8Kind : uint8_t( MX_EK_NONE );
	}

	/**
	 * Gets the size of the largest access to an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the size, in bytes (0 if no instruction accesses the address with a known size).
	 **/
	uint8_t CDisasmAnalysis::AccessSize( uint64_t _ui64Address ) const {
		const auto pRange = XrefsTo( _ui64Address );
		uint8_t ui8Max = 0;
		for ( size_t I = pRange.first; I < pRange.second; ++I ) { ui8Max = std::max( ui8Max, m_vXrefs[I].ui8Size ); }
		return ui8Max;
	}

	/**
	 * Gets the readable bytes from an address up to the end of the readable run.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the number of readable bytes starting at _ui64Address.
	 **/
	uint64_t CDisasmAnalysis::ReadableRun( uint64_t _ui64Address ) const {
		if ( !Contains( _ui64Address ) ) { return 0; }
		size_t I = size_t( _ui64Address - Base() );
		const size_t sStart = I;
		while ( I < m_vFlags.size() && (m_vFlags[I] & MX_F_READABLE) ) { ++I; }
		return I - sStart;
	}

	/**
	 * Gets the unreadable bytes from an address up to the next readable byte.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the number of unreadable bytes starting at _ui64Address.
	 **/
	uint64_t CDisasmAnalysis::UnreadableRun( uint64_t _ui64Address ) const {
		if ( !Contains( _ui64Address ) ) { return 0; }
		size_t I = size_t( _ui64Address - Base() );
		const size_t sStart = I;
		while ( I < m_vFlags.size() && !(m_vFlags[I] & MX_F_READABLE) ) { ++I; }
		return I - sStart;
	}

	/**
	 * Follows code from the entry points.
	 *
	 * \param _dbDecoder The decoder.
	 **/
	void CDisasmAnalysis::Traverse( const CDisassemblerBase &_dbDecoder ) {
		std::deque<uint64_t> dQueue;
		for ( const auto & oOver : m_iInput.mOverrides ) {
			if ( oOver.second == MX_O_DATA ) { AddFlag( oOver.first, MX_F_DATA ); }
		}
		for ( const auto & pRange : m_iInput.vData ) {
			for ( uint64_t I = 0; I < pRange.second && I < MX_AV_MAX_SIZE; ++I ) { AddFlag( pRange.first + I, MX_F_DATA ); }
		}
		auto fFollow = [&]( uint64_t _ui64From ) { return !std::binary_search( m_iInput.vNoFollow.begin(), m_iInput.vNoFollow.end(), _ui64From ); };
		auto fMarkPointer = [&]( uint64_t _ui64Address ) {
			for ( uint32_t I = 0; I < m_iInput.ui8PointerBytes; ++I ) {
				if ( !Readable( _ui64Address + I ) || (Flags( _ui64Address + I ) & (MX_F_CODE_START | MX_F_CODE)) ) { return false; }
			}
			AddFlag( _ui64Address, MX_F_DATA | MX_F_POINTER );
			for ( uint32_t I = 1; I < m_iInput.ui8PointerBytes; ++I ) { AddFlag( _ui64Address + I, MX_F_DATA ); }
			return true;
		};
		for ( uint64_t ui64Ptr : m_iInput.vPointers ) { fMarkPointer( ui64Ptr ); }
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( eEntry.ui64Vector != UINT64_MAX && fMarkPointer( eEntry.ui64Vector ) ) {
				MX_XREF xRef;
				xRef.ui64From = eEntry.ui64Vector;
				xRef.ui64To = eEntry.ui64Address;
				xRef.ui8Kind = MX_XK_VECTOR;
				m_vXrefs.push_back( xRef );
			}
		}
		auto fQueue = [&]( uint64_t _ui64Target, uint32_t _ui32Mode ) {
			if ( !(Flags( _ui64Target ) & (MX_F_CODE_START | MX_F_CODE)) ) { SetMode( _ui64Target, _ui32Mode ); }
			dQueue.push_back( _ui64Target );
		};
		auto fTargetMode = []( const MX_DIS_INSTRUCTION &_diI ) { return (_diI.ui32Effects & MX_DEF_ISA_SWITCH) ? _diI.ui32ModeAfter : _diI.ui32Mode; };
		for ( const auto & oOver : m_iInput.mOverrides ) {
			if ( oOver.second == MX_O_FUNCTION || oOver.second == MX_O_FUNCTION_ALT ) {
				AddFlag( oOver.first, MX_F_FUNCTION | MX_F_LABEL );
				fQueue( oOver.first, oOver.second == MX_O_FUNCTION_ALT ? uint32_t( MX_DM_THUMB ) : uint32_t( 0 ) );
			}
			else if ( oOver.second == MX_O_CODE || oOver.second == MX_O_CODE_ALT ) {
				AddFlag( oOver.first, MX_F_LABEL );
				fQueue( oOver.first, oOver.second == MX_O_CODE_ALT ? uint32_t( MX_DM_THUMB ) : uint32_t( 0 ) );
			}
		}
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( !Readable( eEntry.ui64Address ) ) { continue; }
			AddFlag( eEntry.ui64Address, MX_F_ENTRY | MX_F_FUNCTION | MX_F_LABEL );
			const auto aOver = m_iInput.mOverrides.find( eEntry.ui64Address );
			if ( aOver != m_iInput.mOverrides.end() && aOver->second != MX_O_DATA ) { continue; }
			fQueue( eEntry.ui64Address, eEntry.ui32Mode );
		}

		std::deque<uint64_t> dExecuted;
		for ( uint64_t ui64Exec : m_iInput.vExecuted ) {
			if ( !Readable( ui64Exec ) ) { continue; }
			AddFlag( ui64Exec, MX_F_LABEL );
			dExecuted.push_back( ui64Exec );
		}

		bool bTrusted = false;
		auto fAccepted = [&]( const MX_DIS_INSTRUCTION &_diI ) {
			if ( !_diI.Valid() ) {
				if ( _diI.ui32Errors != MX_DER_NOT_ACCEPTED ) { return false; }
			}
			const uint32_t ui32Accept = bTrusted ? (m_iInput.ui32Accept | MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE) : m_iInput.ui32Accept;
			if ( (_diI.ui64Warnings & MX_DW_UNDOCUMENTED) && !(ui32Accept & MX_DAC_UNDOCUMENTED) ) { return false; }
			if ( (_diI.ui64Warnings & MX_DW_UNSTABLE) && !(ui32Accept & MX_DAC_UNSTABLE) ) { return false; }
			return true;
		};
		auto fXref = [&]( uint64_t _ui64From, uint64_t _ui64To, uint8_t _ui8Kind, bool _bIndexed, uint32_t _ui32Size = 0 ) {
			MX_XREF xRef;
			xRef.ui64From = _ui64From;
			xRef.ui64To = _ui64To;
			xRef.ui8Kind = _ui8Kind;
			xRef.ui8Size = uint8_t( std::min<uint32_t>( _ui32Size, 0xFF ) );
			xRef.bIndexed = _bIndexed;
			m_vXrefs.push_back( xRef );
			AddFlag( _ui64To, MX_F_LABEL );
		};

		auto fNoReturnCall = [&]( const MX_DIS_INSTRUCTION &_diI ) {
			for ( uint8_t I = 0; I < _diI.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
				if ( NoReturn( _diI.ui64Targets[I] ) ) { return true; }
			}
			if ( !_diI.ui8TargetCount && _diI.ui8OperandCount && _diI.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
				(_diI.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) && NoReturn( _diI.oOperands[0].mMemory.ui64Address ) ) { return true; }
			return false;
		};

		auto fOperands = [&]( const MX_DIS_INSTRUCTION &_diI, uint64_t _ui64At ) {
			for ( uint8_t I = 0; I < _diI.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
				const MX_DIS_OPERAND & doOp = _diI.oOperands[I];
				if ( doOp.ui8Kind == MX_DOK_IMMEDIATE && doOp.ui8ValueBytes >= 4 && doOp.ui8DataKind != MX_DDK_FLOAT32 && Readable( doOp.ui64Value ) && _diI.ui8Flow == MX_DFL_NONE ) {
					fXref( _ui64At, doOp.ui64Value, MX_XK_OFFSET, false );
					continue;
				}
				if ( doOp.ui8Kind != MX_DOK_MEMORY ) { continue; }
				const MX_DIS_MEMORY & dmMem = doOp.mMemory;
				const bool bIndexed = (dmMem.ui32Flags & MX_DMF_INDEX) != 0;
				const bool bKnown = (dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN) != 0;
				const uint64_t ui64Target = bKnown ? dmMem.ui64Address : uint64_t( dmMem.i64Displacement );
				if ( !(dmMem.ui32Flags & (MX_DMF_ADDRESS_KNOWN | MX_DMF_DISPLACEMENT)) ) { continue; }
				if ( !bKnown && (dmMem.ui32Flags & MX_DMF_BASE) ) { continue; }
				if ( !bKnown && (dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT) ) { continue; }
				if ( doOp.ui32Flags & MX_DOF_ADDRESS_ONLY ) {
					if ( bKnown ) { fXref( _ui64At, ui64Target, MX_XK_OFFSET, bIndexed ); }
					continue;
				}
				uint8_t ui8Kind = MX_XK_READ;
				if ( (dmMem.ui32Flags & MX_DMF_INDIRECT) || _diI.ui8Flow == MX_DFL_JUMP || (_diI.ui8Flow == MX_DFL_CALL && I == 0) ) { ui8Kind = MX_XK_POINTER; }
				else if ( doOp.ui8Access == MX_DAS_WRITE ) { ui8Kind = MX_XK_WRITE; }
				else if ( doOp.ui8Access == MX_DAS_READ_WRITE ) { ui8Kind = MX_XK_READ_WRITE; }
				fXref( _ui64At, ui64Target, ui8Kind, bIndexed, (ui8Kind == MX_XK_POINTER) ? 0 : doOp.ui32SizeBits / 8 );
			}
		};
		MX_TRACK tTrack;
		MX_DIS_INSTRUCTION diInstr;
		auto fSlot = [&]( uint64_t _ui64At, uint64_t &_ui64Next ) {
			if ( !Readable( _ui64At ) ) { return false; }
			const uint8_t ui8F = Flags( _ui64At );
			if ( !(ui8F & (MX_F_CODE_START | MX_F_CODE)) ) { SetMode( _ui64At, diInstr.ui32Mode ); }
			MX_DIS_INSTRUCTION diSlot;
			Decode( _dbDecoder, _ui64At, MX_DDL_INFO, diSlot );
			if ( !diSlot.ui8Size ) { return false; }
			_ui64Next = diSlot.ui64NextAddress;
			if ( ui8F & MX_F_CODE_START ) { return true; }
			if ( ui8F & (MX_F_CODE | MX_F_DATA) ) {
				++m_sStats.ui64Conflicts;
				return false;
			}
			if ( !fAccepted( diSlot ) ) { return false; }
			for ( uint32_t I = 1; I < diSlot.ui8Size; ++I ) {
				const uint8_t ui8Fi = Flags( _ui64At + I );
				if ( !(ui8Fi & MX_F_READABLE) || (ui8Fi & (MX_F_CODE_START | MX_F_CODE | MX_F_DATA)) ) {
					++m_sStats.ui64Conflicts;
					return false;
				}
			}
			AddFlag( _ui64At, MX_F_CODE_START );
			for ( uint32_t I = 1; I < diSlot.ui8Size; ++I ) { AddFlag( _ui64At + I, MX_F_CODE ); }
			++m_sStats.ui64Instructions;
			m_sStats.ui64Code += diSlot.ui8Size;
			if ( m_iInput.pHelper ) { m_iInput.pHelper->Track( (*this), tTrack, diSlot ); }
			fOperands( diSlot, _ui64At );
			return true;
		};
		uint64_t ui64History[MX_AV_HISTORY];
		size_t sHistory = 0;
		std::vector<MX_DIS_INSTRUCTION> vHistory;
		std::vector<uint64_t> vTargets;
		auto fRemember = [&]( uint64_t _ui64At ) {
			if ( sHistory == MX_AV_HISTORY ) {
				for ( size_t I = 1; I < MX_AV_HISTORY; ++I ) { ui64History[I-1] = ui64History[I]; }
				--sHistory;
			}
			ui64History[sHistory++] = _ui64At;
		};
		while ( !dQueue.empty() || !dExecuted.empty() ) {
			uint64_t ui64Addr;
			if ( !dQueue.empty() ) {
				ui64Addr = dQueue.front();
				dQueue.pop_front();
				bTrusted = false;
			}
			else {
				ui64Addr = dExecuted.front();
				dExecuted.pop_front();
				bTrusted = true;
			}
			sHistory = 0;
			if ( m_iInput.pHelper ) { m_iInput.pHelper->Begin( tTrack ); }
			const uint32_t ui32PathMode = ModeAt( ui64Addr );
			while ( true ) {
				if ( !Readable( ui64Addr ) ) { break; }
				const uint8_t ui8Flags = Flags( ui64Addr );
				if ( ui8Flags & MX_F_CODE_START ) { break; }
				if ( ui8Flags & (MX_F_CODE | MX_F_DATA) ) {
					++m_sStats.ui64Conflicts;
					break;
				}
				SetMode( ui64Addr, ui32PathMode );
				Decode( _dbDecoder, ui64Addr, MX_DDL_INFO, diInstr );
				if ( !diInstr.ui8Size || !fAccepted( diInstr ) ) { break; }
				bool bFits = true;
				for ( uint32_t I = 1; I < diInstr.ui8Size; ++I ) {
					const uint8_t ui8F = Flags( ui64Addr + I );
					if ( !(ui8F & MX_F_READABLE) || (ui8F & (MX_F_CODE_START | MX_F_CODE | MX_F_DATA)) ) {
						bFits = false;
						break;
					}
				}
				if ( !bFits ) {
					++m_sStats.ui64Conflicts;
					break;
				}
				AddFlag( ui64Addr, MX_F_CODE_START );
				for ( uint32_t I = 1; I < diInstr.ui8Size; ++I ) { AddFlag( ui64Addr + I, MX_F_CODE ); }
				++m_sStats.ui64Instructions;
				m_sStats.ui64Code += diInstr.ui8Size;
				if ( m_iInput.pHelper ) { m_iInput.pHelper->Track( (*this), tTrack, diInstr ); }
				fOperands( diInstr, ui64Addr );

				const uint64_t ui64Next = diInstr.ui64NextAddress;
				const uint32_t ui32TargetMode = fTargetMode( diInstr );
				bool bContinue = false;
				auto fTable = [&]() {
					if ( !m_iInput.pHelper || !sHistory || fNoReturnCall( diInstr ) ) { return; }
					vHistory.resize( sHistory );
					for ( size_t I = 0; I < sHistory; ++I ) { Decode( _dbDecoder, ui64History[I], MX_DDL_INFO, vHistory[I] ); }
					MX_JUMP_TABLE jtTable;
					if ( m_iInput.pHelper->JumpTable( (*this), vHistory.data(), vHistory.size(), diInstr, jtTable ) ) {
						jtTable.ui64Jump = ui64Addr;
						if ( AddTable( jtTable, vTargets ) ) {
							for ( uint32_t I = 0; I < jtTable.ui32Count; ++I ) {
								uint64_t ui64T = 0;
								uint32_t ui32M = 0;
								if ( !TableTarget( jtTable, I, ui64T, ui32M ) ) { continue; }
								fXref( ui64Addr, ui64T, MX_XK_CASE, false );
								fQueue( ui64T, ui32M );
							}
						}
					}
				};
				switch ( diInstr.ui8Flow ) {
					case MX_DFL_NONE : {
						bContinue = true;
						break;
					}
					case MX_DFL_LOOP : {}
					case MX_DFL_JUMP_COND : {
						bTrusted = false;
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && fFollow( ui64Addr ); ++I ) {
							fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_BRANCH, false );
							fQueue( diInstr.ui64Targets[I], ui32TargetMode );
						}
						if ( !diInstr.ui8TargetCount && (diInstr.ui32FlowFlags & MX_DFF_INDIRECT) ) { fTable(); }
						bContinue = true;
						break;
					}
					case MX_DFL_JUMP : {
						if ( diInstr.ui8TargetCount ) {
							for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && fFollow( ui64Addr ); ++I ) {
								fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_JUMP, false );
								fQueue( diInstr.ui64Targets[I], ui32TargetMode );
							}
						}
						else if ( diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
							(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) ) {
							const uint64_t ui64Ptr = diInstr.oOperands[0].mMemory.ui64Address;
							const bool bWraps = (diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_WRAPS_PAGE) && m_iInput.ui8PointerBytes == 2;
							const uint64_t ui64Last = bWraps ? (ui64Ptr & ~uint64_t( 0xFF )) : ui64Ptr + (m_iInput.ui8PointerBytes - 1);
							if ( ui64Ptr >= m_iInput.ui64TrustFirst && ui64Ptr < m_iInput.ui64TrustEnd && ui64Last >= m_iInput.ui64TrustFirst && ui64Last < m_iInput.ui64TrustEnd &&
								!(Flags( ui64Ptr ) & MX_F_POINTER) ) {
								uint64_t ui64Target = 0;
								bool bRead = false;
								if ( bWraps ) {
									if ( Readable( ui64Ptr ) && Readable( ui64Last ) ) {
										ui64Target = uint64_t( m_iInput.vBytes[size_t( ui64Ptr - Base() )] ) | (uint64_t( m_iInput.vBytes[size_t( ui64Last - Base() )] ) << 8);
										bRead = true;
									}
								}
								else { bRead = ReadPointer( ui64Ptr, ui64Target ); }
								if ( bRead ) {
									uint32_t ui32M = diInstr.ui32Mode;
									if ( m_iInput.pHelper ) { m_iInput.pHelper->CodeAddress( ui64Target, ui32M ); }
									fXref( ui64Addr, ui64Target, MX_XK_INDIRECT, false );
									fQueue( ui64Target, ui32M );
								}
							}
						}
						else { fTable(); }
						break;
					}
					case MX_DFL_CALL : {
						bTrusted = false;
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && fFollow( ui64Addr ); ++I ) {
							fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_CALL, false );
							AddFlag( diInstr.ui64Targets[I], MX_F_FUNCTION );
							fQueue( diInstr.ui64Targets[I], ui32TargetMode );
						}
						bContinue = !fNoReturnCall( diInstr );
						break;
					}
					case MX_DFL_REPEAT : {
						bContinue = true;
						break;
					}
					default : {
						bContinue = (diInstr.ui32FlowFlags & MX_DFF_FALLS_THROUGH) != 0;
						break;
					}
				}
				uint64_t ui64After = ui64Next;
				fRemember( ui64Addr );
				if ( diInstr.ui8DelaySlots && diInstr.ui8Flow != MX_DFL_NONE ) {
					for ( uint8_t S = 0; S < diInstr.ui8DelaySlots; ++S ) {
						uint64_t ui64SlotNext = ui64After;
						if ( !fSlot( ui64After, ui64SlotNext ) || ui64SlotNext <= ui64After ) {
							bContinue = false;
							break;
						}
						fRemember( ui64After );
						ui64After = ui64SlotNext;
					}
				}
				if ( !bContinue || ui64After <= ui64Addr ) { break; }
				ui64Addr = ui64After;
			}
		}
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( (m_vFlags[I] & MX_F_FUNCTION) && !(m_vFlags[I] & MX_F_CODE_START) ) { m_vFlags[I] &= uint8_t( ~MX_F_FUNCTION ); }
		}
		std::stable_sort( m_vTables.begin(), m_vTables.end(), []( const MX_JUMP_TABLE &_jtL, const MX_JUMP_TABLE &_jtR ) { return _jtL.ui64Table < _jtR.ui64Table; } );
		std::vector<MX_JUMP_TABLE> vKept;
		m_vTableJumps.clear();
		for ( const auto & jtT : m_vTables ) {
			if ( !vKept.empty() && jtT.ui64Table < vKept.back().ui64Table + TableBytes( vKept.back() ) ) {
				MX_JUMP_TABLE & jtBack = vKept.back();
				if ( jtT.ui64Table == jtBack.ui64Table && jtT.ui8EntryBytes == jtBack.ui8EntryBytes && jtT.ui64Base == jtBack.ui64Base && jtT.bSigned == jtBack.bSigned ) {
					jtBack.ui32Count = std::max( jtBack.ui32Count, jtT.ui32Count );
				}
				m_vTableJumps.push_back( { jtT.ui64Jump, uint32_t( vKept.size() - 1 ) } );
				continue;
			}
			vKept.push_back( jtT );
			m_vTableJumps.push_back( { jtT.ui64Jump, uint32_t( vKept.size() - 1 ) } );
		}
		m_vTables = std::move( vKept );
		std::sort( m_vTableJumps.begin(), m_vTableJumps.end() );
	}

	/**
	 * Finds functions that never return (no path from the start reaches a return) and adds them to m_vNoReturn.
	 *
	 * \param _dbDecoder The decoder.
	 * \return Returns true if a function was found that code was followed past a call to (so the analysis must be repeated).
	 **/
	bool CDisasmAnalysis::FindNoReturn( const CDisassemblerBase &_dbDecoder ) {
		const size_t sFuncs = m_vFunctions.size();
		if ( !sFuncs ) { return false; }
		std::vector<uint64_t> vStarts;
		vStarts.reserve( size_t( m_sStats.ui64Instructions ) );
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( m_vFlags[I] & MX_F_CODE_START ) { vStarts.push_back( Base() + I ); }
		}
		std::vector<uint32_t> vSeen( vStarts.size(), 0 );
		std::vector<std::vector<uint32_t>> vDependents( sFuncs );
		std::vector<uint8_t> vPending( sFuncs, 1 );
		std::vector<uint64_t> vNew;
		std::vector<uint64_t> vStack;
		MX_DIS_INSTRUCTION diInstr;
		uint64_t ui64From = 0;
		uint32_t ui32Stamp = 0;
		auto fIndex = [&]( uint64_t _ui64Address ) {
			auto aIt = std::lower_bound( vStarts.begin(), vStarts.end(), _ui64Address );
			return (aIt != vStarts.end() && (*aIt) == _ui64Address) ? size_t( aIt - vStarts.begin() ) : SIZE_MAX;
		};
		bool bAny = true;
		for ( uint32_t R = 0; bAny && R < 64; ++R ) {
			bAny = false;
			for ( uint32_t F = 0; F < uint32_t( sFuncs ); ++F ) {
				if ( !vPending[F] ) { continue; }
				vPending[F] = 0;
				const uint64_t ui64Start = m_vFunctions[F].ui64Start;
				if ( NoReturn( ui64Start ) ) { continue; }
				++ui32Stamp;
				bool bReturns = false;
				auto fDepend = [&]( uint64_t _ui64Target ) {
					const uint32_t ui32G = FunctionStartingAt( _ui64Target );
					if ( ui32G != MX_AV_NO_FUNCTION && ui32G < sFuncs && ui32G != F ) { vDependents[ui32G].push_back( F ); }
				};
				vStack.clear();
				vStack.push_back( ui64Start );
				while ( !vStack.empty() && !bReturns ) {
					const uint64_t ui64Addr = vStack.back();
					vStack.pop_back();
					const size_t sIdx = fIndex( ui64Addr );
					if ( sIdx == SIZE_MAX ) {
						bReturns = true;
						break;
					}
					if ( vSeen[sIdx] == ui32Stamp ) { continue; }
					vSeen[sIdx] = ui32Stamp;
					if ( ui64Addr != ui64Start && (Flags( ui64Addr ) & MX_F_FUNCTION) ) {
						fDepend( ui64Addr );
						if ( !NoReturn( ui64Addr ) ) { bReturns = true; }
						continue;
					}
					DecodeFlow( _dbDecoder, ui64Addr, MX_DDL_INFO, diInstr, ui64From );
					if ( !diInstr.ui8Size ) { continue; }
					if ( std::binary_search( m_iInput.vNoFollow.begin(), m_iInput.vNoFollow.end(), ui64From ) ) {
						if ( diInstr.ui8Flow == MX_DFL_CALL ) { vStack.push_back( diInstr.ui64NextAddress ); }
						else {
							bReturns = true;
							break;
						}
						continue;
					}
					switch ( diInstr.ui8Flow ) {
						case MX_DFL_RETURN : {}
						case MX_DFL_RETURN_COND : {}
						case MX_DFL_RETURN_INTERRUPT : {
							bReturns = true;
							break;
						}
						case MX_DFL_CALL : {
							bool bNoRet = false;
							for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
								fDepend( diInstr.ui64Targets[I] );
								bNoRet = bNoRet || NoReturn( diInstr.ui64Targets[I] );
							}
							if ( !diInstr.ui8TargetCount && diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
								(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) ) { bNoRet = NoReturn( diInstr.oOperands[0].mMemory.ui64Address ); }
							if ( !bNoRet ) { vStack.push_back( diInstr.ui64NextAddress ); }
							break;
						}
						case MX_DFL_JUMP : {
							if ( diInstr.ui8TargetCount ) {
								for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) { vStack.push_back( diInstr.ui64Targets[I] ); }
							}
							else if ( const MX_JUMP_TABLE * pjtTable = TableOfJump( ui64From ) ) {
								for ( uint32_t I = 0; I < pjtTable->ui32Count; ++I ) {
									uint64_t ui64T;
									if ( TableTarget( (*pjtTable), I, ui64T ) ) { vStack.push_back( ui64T ); }
								}
							}
							else if ( diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
								(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) && NoReturn( diInstr.oOperands[0].mMemory.ui64Address ) ) {}
							else { bReturns = true; }
							break;
						}
						case MX_DFL_LOOP : {}
						case MX_DFL_JUMP_COND : {
							vStack.push_back( diInstr.ui64NextAddress );
							for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) { vStack.push_back( diInstr.ui64Targets[I] ); }
							if ( !diInstr.ui8TargetCount ) {
								if ( const MX_JUMP_TABLE * pjtTable = TableOfJump( ui64From ) ) {
									for ( uint32_t I = 0; I < pjtTable->ui32Count; ++I ) {
										uint64_t ui64T;
										if ( TableTarget( (*pjtTable), I, ui64T ) ) { vStack.push_back( ui64T ); }
									}
								}
								else if ( diInstr.ui32FlowFlags & MX_DFF_INDIRECT ) { bReturns = true; }
							}
							break;
						}
						case MX_DFL_NONE : {}
						case MX_DFL_REPEAT : {
							vStack.push_back( diInstr.ui64NextAddress );
							break;
						}
						default : {
							if ( diInstr.ui32FlowFlags & MX_DFF_FALLS_THROUGH ) { vStack.push_back( diInstr.ui64NextAddress ); }
							break;
						}
					}
				}
				if ( bReturns ) { continue; }
				m_vNoReturn.insert( std::upper_bound( m_vNoReturn.begin(), m_vNoReturn.end(), ui64Start ), ui64Start );
				m_vFunctions[F].bNoReturn = true;
				vNew.push_back( ui64Start );
				++m_sStats.ui64NoReturn;
				bAny = true;
				for ( uint32_t ui32D : vDependents[F] ) { vPending[ui32D] = 1; }
			}
		}
		for ( uint64_t ui64Func : vNew ) {
			const auto pRange = XrefsTo( ui64Func );
			for ( size_t I = pRange.first; I < pRange.second; ++I ) {
				const MX_XREF & xRef = m_vXrefs[I];
				if ( xRef.ui8Kind != MX_XK_CALL ) { continue; }
				Decode( _dbDecoder, xRef.ui64From, MX_DDL_LENGTH, diInstr );
				if ( diInstr.ui8Size && (Flags( xRef.ui64From + diInstr.ui8Size ) & MX_F_CODE_START) ) { return true; }
			}
		}
		return false;
	}

	/**
	 * Finds the instructions of each function.
	 *
	 * \param _dbDecoder The decoder.
	 **/
	void CDisasmAnalysis::BuildFunctions( const CDisassemblerBase &_dbDecoder ) {
		std::vector<uint64_t> vPromote;
		for ( uint32_t P = 0; P < MX_AV_PROMOTE_PASSES; ++P ) {
			m_vFunctions.clear();
			m_vChunks.clear();
			vPromote.clear();
			BuildFunctionsOnce( _dbDecoder, vPromote );
			if ( vPromote.empty() || P + 1 == MX_AV_PROMOTE_PASSES ) { break; }
			for ( uint64_t ui64Addr : vPromote ) { AddFlag( ui64Addr, MX_F_FUNCTION | MX_F_LABEL ); }
		}
	}

	/**
	 * Finds the instructions of each function once, and gets the shared tails that should become functions.
	 *
	 * \param _dbDecoder The decoder.
	 * \param _vPromote Receives the addresses of code that is only jumped to, by more than one function.
	 **/
	void CDisasmAnalysis::BuildFunctionsOnce( const CDisassemblerBase &_dbDecoder, std::vector<uint64_t> &_vPromote ) {
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( (m_vFlags[I] & (MX_F_FUNCTION | MX_F_CODE_START)) == (MX_F_FUNCTION | MX_F_CODE_START) ) {
				MX_FUNCTION fFunc;
				fFunc.ui64Start = Base() + I;
				fFunc.ui64End = fFunc.ui64Start;
				fFunc.ui8Entry = EntryAt( fFunc.ui64Start );
				m_vFunctions.push_back( fFunc );
			}
		}
		std::vector<uint64_t> vStarts;
		vStarts.reserve( size_t( m_sStats.ui64Instructions ) );
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( m_vFlags[I] & MX_F_CODE_START ) { vStarts.push_back( Base() + I ); }
		}
		std::vector<uint32_t> vOwner( vStarts.size(), MX_AV_NO_FUNCTION );
		std::vector<uint32_t> vJumper( vStarts.size(), MX_AV_NO_FUNCTION );
		std::vector<uint8_t> vEdge( vStarts.size(), 0 );
		std::vector<uint8_t> vSize( vStarts.size(), 0 );
		enum MX_EDGE : uint8_t {
			MX_E_FLOW														= (1U << 0),
			MX_E_JUMP														= (1U << 1),
			MX_E_SHARED														= (1U << 2),
		};
		auto fIndex = [&]( uint64_t _ui64Address ) {
			auto aIt = std::lower_bound( vStarts.begin(), vStarts.end(), _ui64Address );
			return (aIt != vStarts.end() && (*aIt) == _ui64Address) ? size_t( aIt - vStarts.begin() ) : SIZE_MAX;
		};
		std::vector<std::pair<uint64_t, uint8_t>> vStack;
		MX_DIS_INSTRUCTION diInstr;
		uint64_t ui64From = 0;
		for ( uint32_t F = 0; F < uint32_t( m_vFunctions.size() ); ++F ) {
			MX_FUNCTION & fFunc = m_vFunctions[F];
			vStack.clear();
			vStack.emplace_back( fFunc.ui64Start, uint8_t( 0 ) );
			while ( !vStack.empty() ) {
				const uint64_t ui64Addr = vStack.back().first;
				const uint8_t ui8Kind = vStack.back().second;
				vStack.pop_back();
				if ( !(Flags( ui64Addr ) & MX_F_CODE_START) ) { continue; }
				const size_t sIdx = fIndex( ui64Addr );
				if ( sIdx == SIZE_MAX ) { continue; }
				if ( ui8Kind ) {
					vEdge[sIdx] |= ui8Kind;
					if ( ui8Kind == MX_E_JUMP ) {
						if ( vJumper[sIdx] == MX_AV_NO_FUNCTION ) { vJumper[sIdx] = F; }
						else if ( vJumper[sIdx] != F ) { vEdge[sIdx] |= MX_E_SHARED; }
					}
				}
				if ( vOwner[sIdx] != MX_AV_NO_FUNCTION ) { continue; }
				if ( ui64Addr != fFunc.ui64Start && (Flags( ui64Addr ) & MX_F_FUNCTION) ) { continue; }
				DecodeFlow( _dbDecoder, ui64Addr, MX_DDL_INFO, diInstr, ui64From );
				if ( !diInstr.ui8Size ) { continue; }
				vOwner[sIdx] = F;
				vSize[sIdx] = diInstr.ui8Size;
				++fFunc.ui32Instructions;
				fFunc.ui64End = std::max( fFunc.ui64End, ui64Addr + diInstr.ui8Size );
				const bool bFollow = !std::binary_search( m_iInput.vNoFollow.begin(), m_iInput.vNoFollow.end(), ui64From );
				switch ( diInstr.ui8Flow ) {
					case MX_DFL_CALL : {
						bool bNoRet = false;
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && bFollow; ++I ) { bNoRet = bNoRet || NoReturn( diInstr.ui64Targets[I] ); }
						if ( !diInstr.ui8TargetCount && diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
							(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) ) { bNoRet = NoReturn( diInstr.oOperands[0].mMemory.ui64Address ); }
						if ( !bNoRet ) { vStack.emplace_back( diInstr.ui64NextAddress, uint8_t( MX_E_FLOW ) ); }
						break;
					}
					case MX_DFL_NONE : {}
					case MX_DFL_REPEAT : {
						vStack.emplace_back( diInstr.ui64NextAddress, uint8_t( MX_E_FLOW ) );
						break;
					}
					case MX_DFL_LOOP : {}
					case MX_DFL_JUMP_COND : {
						vStack.emplace_back( diInstr.ui64NextAddress, uint8_t( MX_E_FLOW ) );
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && bFollow; ++I ) { vStack.emplace_back( diInstr.ui64Targets[I], uint8_t( MX_E_FLOW ) ); }
						if ( !diInstr.ui8TargetCount && bFollow ) {
							if ( const MX_JUMP_TABLE * pjtTable = TableOfJump( ui64From ) ) {
								for ( uint32_t I = 0; I < pjtTable->ui32Count; ++I ) {
									uint64_t ui64T;
									if ( TableTarget( (*pjtTable), I, ui64T ) ) { vStack.emplace_back( ui64T, uint8_t( MX_E_FLOW ) ); }
								}
							}
						}
						break;
					}
					case MX_DFL_JUMP : {
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && bFollow; ++I ) { vStack.emplace_back( diInstr.ui64Targets[I], uint8_t( MX_E_JUMP ) ); }
						if ( !diInstr.ui8TargetCount ) {
							const MX_JUMP_TABLE * pjtTable = TableOfJump( ui64From );
							if ( pjtTable ) {
								for ( uint32_t I = 0; I < pjtTable->ui32Count; ++I ) {
									uint64_t ui64T;
									if ( TableTarget( (*pjtTable), I, ui64T ) ) { vStack.emplace_back( ui64T, uint8_t( MX_E_FLOW ) ); }
								}
							}
						}
						break;
					}
					default : {
						if ( diInstr.ui32FlowFlags & MX_DFF_FALLS_THROUGH ) { vStack.emplace_back( diInstr.ui64NextAddress, uint8_t( MX_E_FLOW ) ); }
						break;
					}
				}
			}
		}
		for ( size_t I = 0; I < vStarts.size(); ++I ) {
			if ( (vEdge[I] & (MX_E_SHARED | MX_E_FLOW)) == MX_E_SHARED && !(Flags( vStarts[I] ) & MX_F_FUNCTION) ) { _vPromote.push_back( vStarts[I] ); }
		}
		for ( const auto & xRef : m_vXrefs ) {
			if ( xRef.ui8Kind != MX_XK_CALL ) { continue; }
			const uint32_t ui32F = FunctionStartingAt( xRef.ui64To );
			if ( ui32F != MX_AV_NO_FUNCTION ) { ++m_vFunctions[ui32F].ui32Callers; }
		}
		for ( size_t I = 0; I < vStarts.size(); ++I ) {
			if ( vOwner[I] == MX_AV_NO_FUNCTION ) { continue; }
			const uint64_t ui64Addr = vStarts[I];
			const uint64_t ui64End = ui64Addr + vSize[I];
			if ( !m_vChunks.empty() && m_vChunks.back().ui32Function == vOwner[I] && m_vChunks.back().ui64End == ui64Addr ) {
				m_vChunks.back().ui64End = ui64End;
			}
			else {
				MX_CHUNK cChunk;
				cChunk.ui64Start = ui64Addr;
				cChunk.ui64End = ui64End;
				cChunk.ui32Function = vOwner[I];
				m_vChunks.push_back( cChunk );
			}
		}
	}

	/**
	 * Marks thunks and tail calls.
	 *
	 * \param _dbDecoder The decoder.
	 **/
	void CDisasmAnalysis::FindThunks( const CDisassemblerBase &_dbDecoder ) {
		m_vTailCalls.clear();
		MX_DIS_INSTRUCTION diInstr;
		for ( auto & xRef : m_vXrefs ) {
			if ( xRef.ui8Kind != MX_XK_JUMP ) { continue; }
			const uint32_t ui32To = FunctionStartingAt( xRef.ui64To );
			if ( ui32To == MX_AV_NO_FUNCTION ) { continue; }
			const uint32_t ui32From = FunctionAt( xRef.ui64From );
			if ( ui32From == ui32To ) { continue; }
			xRef.ui8Kind = MX_XK_TAIL_CALL;
			m_vTailCalls.push_back( xRef.ui64From );
		}
		for ( const auto & xRef : m_vXrefs ) {
			if ( xRef.ui8Kind != MX_XK_POINTER || !(Flags( xRef.ui64To ) & MX_F_POINTER) ) { continue; }
			Decode( _dbDecoder, xRef.ui64From, MX_DDL_INFO, diInstr );
			if ( diInstr.ui8Flow == MX_DFL_JUMP && !diInstr.ui8TargetCount ) { m_vTailCalls.push_back( xRef.ui64From ); }
		}
		std::sort( m_vTailCalls.begin(), m_vTailCalls.end() );
		m_vTailCalls.erase( std::unique( m_vTailCalls.begin(), m_vTailCalls.end() ), m_vTailCalls.end() );
		m_sStats.ui64TailCalls = m_vTailCalls.size();
		m_sStats.ui64Thunks = 0;
		for ( auto & fFunc : m_vFunctions ) {
			if ( fFunc.ui32Instructions < 1 || fFunc.ui32Instructions > 2 ) { continue; }
			Decode( _dbDecoder, fFunc.ui64Start, MX_DDL_INFO, diInstr );
			if ( diInstr.ui8Flow != MX_DFL_JUMP || fFunc.ui32Instructions != 1U + diInstr.ui8DelaySlots ) { continue; }
			if ( diInstr.ui8TargetCount ) {
				if ( !(Flags( diInstr.ui64Targets[0] ) & MX_F_CODE_START) ) { continue; }
				fFunc.ui8Thunk = MX_TK_DIRECT;
				fFunc.ui64Thunk = diInstr.ui64Targets[0];
			}
			else if ( diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY && (diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) &&
				!(diInstr.oOperands[0].mMemory.ui32Flags & (MX_DMF_BASE | MX_DMF_INDEX)) && (Flags( diInstr.oOperands[0].mMemory.ui64Address ) & MX_F_POINTER) ) {
				fFunc.ui8Thunk = MX_TK_POINTER;
				fFunc.ui64Thunk = diInstr.oOperands[0].mMemory.ui64Address;
			}
			else { continue; }
			++m_sStats.ui64Thunks;
		}
	}

	/**
	 * Finds strings in data.
	 **/
	void CDisasmAnalysis::FindStrings() {
		m_vStrings.clear();
		if ( m_iInput.ui8Strings == MX_SS_NONE ) { return; }
		const uint32_t ui32Min = std::max<uint32_t>( m_iInput.ui8MinString, 2 );
		std::vector<uint64_t> vCandidates;
		for ( const auto & xRef : m_vXrefs ) {
			switch ( xRef.ui8Kind ) {
				case MX_XK_READ : {}
				case MX_XK_READ_WRITE : {}
				case MX_XK_POINTER : {}
				case MX_XK_OFFSET : {
					vCandidates.push_back( xRef.ui64To );
					break;
				}
				default : {}
			}
		}
		std::sort( vCandidates.begin(), vCandidates.end() );
		vCandidates.erase( std::unique( vCandidates.begin(), vCandidates.end() ), vCandidates.end() );
		MX_STRING sStr;
		uint64_t ui64Covered = 0;
		bool bAny = false;
		for ( uint64_t ui64Addr : vCandidates ) {
			if ( bAny && ui64Addr < ui64Covered ) { continue; }
			if ( !ProbeString( ui64Addr, ui32Min, false, sStr ) ) { continue; }
			m_vStrings.push_back( sStr );
			ui64Covered = sStr.ui64Address + sStr.ui32Bytes;
			bAny = true;
		}
		if ( m_iInput.ui8Strings == MX_SS_ALL ) {
			std::vector<MX_STRING> vFound;
			size_t sNext = 0;
			const uint64_t ui64End = Base() + Size();
			for ( uint64_t ui64Addr = Base(); ui64Addr < ui64End; ) {
				while ( sNext < m_vStrings.size() && m_vStrings[sNext].ui64Address + m_vStrings[sNext].ui32Bytes <= ui64Addr ) { ++sNext; }
				if ( sNext < m_vStrings.size() && m_vStrings[sNext].ui64Address <= ui64Addr ) {
					ui64Addr = m_vStrings[sNext].ui64Address + m_vStrings[sNext].ui32Bytes;
					continue;
				}
				const uint8_t ui8F = Flags( ui64Addr );
				if ( !(ui8F & MX_F_READABLE) || (ui8F & (MX_F_CODE_START | MX_F_CODE | MX_F_POINTER)) || !m_iInput.vBytes[size_t( ui64Addr - Base() )] ) {
					++ui64Addr;
					continue;
				}
				if ( ProbeString( ui64Addr, ui32Min + 1, true, sStr ) ) {
					const uint64_t ui64Stop = sNext < m_vStrings.size() ? m_vStrings[sNext].ui64Address : ui64End;
					if ( sStr.ui64Address + sStr.ui32Bytes <= ui64Stop ) {
						vFound.push_back( sStr );
						ui64Addr += sStr.ui32Bytes;
						continue;
					}
				}
				++ui64Addr;
			}
			if ( !vFound.empty() ) {
				m_vStrings.insert( m_vStrings.end(), vFound.begin(), vFound.end() );
				std::sort( m_vStrings.begin(), m_vStrings.end(), []( const MX_STRING &_sL, const MX_STRING &_sR ) { return _sL.ui64Address < _sR.ui64Address; } );
			}
		}
		m_sStats.ui64Strings = m_vStrings.size();
	}

	/**
	 * Gets the string that holds an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the string, or nullptr.
	 **/
	const CDisasmAnalysis::MX_STRING * CDisasmAnalysis::StringAt( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vStrings.begin(), m_vStrings.end(), _ui64Address, []( uint64_t _ui64A, const MX_STRING &_sS ) { return _ui64A < _sS.ui64Address; } );
		if ( aIt == m_vStrings.begin() ) { return nullptr; }
		--aIt;
		return (_ui64Address - aIt->ui64Address < aIt->ui32Bytes) ? &(*aIt) : nullptr;
	}

	/**
	 * Gets a character of a string candidate.
	 *
	 * \param _ui64Address The address.
	 * \param _bUtf16 True for UTF-16.
	 * \param _ui32Char Receives the character.
	 * \param _ui32Bytes Receives the number of bytes it takes.
	 * \return Returns false if the bytes cannot be part of a string (a terminator returns true with _ui32Char 0).
	 **/
	bool CDisasmAnalysis::StringChar( uint64_t _ui64Address, bool _bUtf16, uint32_t &_ui32Char, uint32_t &_ui32Bytes ) const {
		auto fByte = [&]( uint64_t _ui64A, uint8_t &_ui8B ) {
			const uint8_t ui8F = Flags( _ui64A );
			if ( !(ui8F & MX_F_READABLE) || (ui8F & (MX_F_CODE_START | MX_F_CODE | MX_F_POINTER | MX_F_DATA)) ) { return false; }
			_ui8B = m_iInput.vBytes[size_t( _ui64A - Base() )];
			return true;
		};
		auto fPrintable = []( uint32_t _ui32C ) {
			if ( _ui32C == 0x09 || _ui32C == 0x0A || _ui32C == 0x0D ) { return true; }
			if ( _ui32C >= 0x20 && _ui32C < 0x7F ) { return true; }
			return (_ui32C >= 0xA0 && _ui32C <= 0x24F) || (_ui32C >= 0x370 && _ui32C <= 0x52F) || (_ui32C >= 0x2010 && _ui32C <= 0x206F) ||
				(_ui32C >= 0x3000 && _ui32C <= 0x9FFF) || (_ui32C >= 0xAC00 && _ui32C <= 0xD7A3) || (_ui32C >= 0xFF00 && _ui32C <= 0xFFEF);
		};
		uint8_t ui8A = 0, ui8B = 0;
		if ( !fByte( _ui64Address, ui8A ) ) { return false; }
		if ( _bUtf16 ) {
			if ( !fByte( _ui64Address + 1, ui8B ) ) { return false; }
			_ui32Char = uint32_t( ui8A ) | (uint32_t( ui8B ) << 8);
			_ui32Bytes = 2;
			return _ui32Char == 0 || fPrintable( _ui32Char );
		}
		_ui32Bytes = 1;
		if ( ui8A < 0x80 ) {
			_ui32Char = ui8A;
			return ui8A == 0 || fPrintable( ui8A );
		}
		uint32_t ui32Len = 0;
		if ( ui8A >= 0xC2 && ui8A <= 0xDF ) { ui32Len = 2; _ui32Char = ui8A & 0x1F; }
		else if ( ui8A >= 0xE0 && ui8A <= 0xEF ) { ui32Len = 3; _ui32Char = ui8A & 0x0F; }
		else if ( ui8A >= 0xF0 && ui8A <= 0xF4 ) { ui32Len = 4; _ui32Char = ui8A & 0x07; }
		else { return false; }
		for ( uint32_t I = 1; I < ui32Len; ++I ) {
			if ( !fByte( _ui64Address + I, ui8B ) || (ui8B & 0xC0) != 0x80 ) { return false; }
			_ui32Char = (_ui32Char << 6) | (ui8B & 0x3F);
		}
		const uint32_t ui32Min = ui32Len == 2 ? 0x80 : (ui32Len == 3 ? 0x800 : 0x10000);
		if ( _ui32Char < ui32Min || _ui32Char > 0x10FFFF || (_ui32Char >= 0xD800 && _ui32Char <= 0xDFFF) ) { return false; }
		_ui32Bytes = ui32Len;
		return true;
	}

	/**
	 * Examines bytes for a string.
	 *
	 * \param _ui64Address The first byte.
	 * \param _ui32MinChars The fewest characters.
		 * \param _bAligned True for a string nothing refers to: UTF-16 strings must start at an even address, and only Latin
		 *	characters are accepted (referenced strings may use one other script).
	 * \param _sString Receives the string.
	 * \return Returns true if a terminated string of at least _ui32MinChars characters starts at _ui64Address.
	 **/
	bool CDisasmAnalysis::ProbeString( uint64_t _ui64Address, uint32_t _ui32MinChars, bool _bAligned, MX_STRING &_sString ) const {
		for ( uint32_t E = 0; E < 2; ++E ) {
			const bool bUtf16 = E == 0;
			if ( bUtf16 && _bAligned && (_ui64Address & 1) ) { continue; }
			uint64_t ui64Addr = _ui64Address;
			uint32_t ui32Chars = 0, ui32Words = 0, ui32Ascii = 0, ui32Scripts = 0, ui32Letters = 0, ui32Run = 0, ui32AsciiAlnum = 0, ui32Repeat = 0, ui32MaxRepeat = 0, ui32Prev = 0;
			bool bMulti = false, bDone = false, bForeign = false;
			while ( ui64Addr - _ui64Address < MX_AV_MAX_STRING ) {
				uint32_t ui32C = 0, ui32B = 0;
				if ( !StringChar( ui64Addr, bUtf16, ui32C, ui32B ) ) { break; }
				ui64Addr += ui32B;
				if ( !ui32C ) {
					bDone = true;
					break;
				}
				++ui32Chars;
				if ( ui32B > 1 && !bUtf16 ) { bMulti = true; }
				const bool bLetter = (ui32C >= 0x41 && ui32C <= 0x5A) || (ui32C >= 0x61 && ui32C <= 0x7A) || ui32C >= 0xC0;
				ui32Repeat = (ui32C == ui32Prev) ? ui32Repeat + 1 : 1;
				ui32MaxRepeat = std::max( ui32MaxRepeat, ui32Repeat );
				ui32Prev = ui32C;
				if ( (ui32C >= 0x30 && ui32C <= 0x39) || (ui32C >= 0x41 && ui32C <= 0x5A) || (ui32C >= 0x61 && ui32C <= 0x7A) ) { ++ui32AsciiAlnum; }
				ui32Run = bLetter ? ui32Run + 1 : 0;
				ui32Letters = std::max( ui32Letters, ui32Run );
				if ( ui32C < 0x80 ) {
					++ui32Ascii;
					if ( (ui32C >= 0x30 && ui32C <= 0x39) || (ui32C >= 0x41 && ui32C <= 0x5A) || (ui32C >= 0x61 && ui32C <= 0x7A) || ui32C == 0x20 ) { ++ui32Words; }
				}
				else {
					++ui32Words;
					if ( ui32C >= 0x100 ) {
						bForeign = true;
						if ( ui32C >= 0x370 && ui32C <= 0x52F ) { ui32Scripts |= 1; }
						else if ( ui32C >= 0x3000 && ui32C <= 0x9FFF ) { ui32Scripts |= 2; }
						else if ( ui32C >= 0xAC00 && ui32C <= 0xD7A3 ) { ui32Scripts |= 4; }
						else if ( ui32C >= 0xFF00 && ui32C <= 0xFFEF ) { ui32Scripts |= 2; }
						else if ( ui32C < 0x2010 || ui32C > 0x206F ) { ui32Scripts |= 8; }
					}
				}
			}
			if ( !bDone || ui32Chars < _ui32MinChars ) { continue; }
			if ( ui32Words * 2 < ui32Chars ) { continue; }
			if ( bForeign && (_bAligned || (ui32Scripts & (ui32Scripts - 1)) || ui32AsciiAlnum || ui32MaxRepeat >= 3) ) { continue; }
			if ( _bAligned && ui32Letters < 4 ) { continue; }
			if ( bUtf16 && ui32Ascii * 4 < ui32Chars && ui32Chars < 8 ) { continue; }
			_sString.ui64Address = _ui64Address;
			_sString.ui32Bytes = uint32_t( ui64Addr - _ui64Address );
			_sString.ui32Chars = ui32Chars;
			_sString.ui8Encoding = bUtf16 ? uint8_t( MX_SE_UTF16 ) : (bMulti ? uint8_t( MX_SE_UTF8 ) : uint8_t( MX_SE_ASCII ));
			return true;
		}
		return false;
	}

	/**
	 * Reads a string as text (control characters are written as C escapes).
	 *
	 * \param _sString The string.
	 * \param _sMaxChars The most characters returned (an ellipsis follows if the string is longer).
	 * \return Returns the text.
	 **/
	std::wstring CDisasmAnalysis::StringText( const MX_STRING &_sString, size_t _sMaxChars ) const {
		std::wstring wsRet;
		const bool bUtf16 = _sString.ui8Encoding == MX_SE_UTF16;
		uint64_t ui64Addr = _sString.ui64Address;
		const uint64_t ui64End = _sString.ui64Address + _sString.ui32Bytes;
		size_t sChars = 0;
		while ( ui64Addr < ui64End ) {
			uint32_t ui32C = 0, ui32B = 0;
			if ( !StringChar( ui64Addr, bUtf16, ui32C, ui32B ) || !ui32C ) { break; }
			ui64Addr += ui32B;
			if ( sChars++ == _sMaxChars ) {
				wsRet.push_back( wchar_t( 0x2026 ) );
				break;
			}
			switch ( ui32C ) {
				case 0x09 : { wsRet.push_back( L'\\' ); wsRet.push_back( L't' ); break; }
				case 0x0A : { wsRet.push_back( L'\\' ); wsRet.push_back( L'n' ); break; }
				case 0x0D : { wsRet.push_back( L'\\' ); wsRet.push_back( L'r' ); break; }
				case 0x22 : {}
				case 0x5C : { wsRet.push_back( L'\\' ); wsRet.push_back( wchar_t( ui32C ) ); break; }
				default : {
					if ( ui32C >= 0x10000 && sizeof( wchar_t ) == 2 ) {
						ui32C -= 0x10000;
						wsRet.push_back( wchar_t( 0xD800 + (ui32C >> 10) ) );
						wsRet.push_back( wchar_t( 0xDC00 + (ui32C & 0x3FF) ) );
					}
					else { wsRet.push_back( wchar_t( ui32C ) ); }
				}
			}
		}
		return wsRet;
	}

}	// namespace mx
