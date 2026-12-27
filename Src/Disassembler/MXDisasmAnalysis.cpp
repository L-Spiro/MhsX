#include "MXDisasmAnalysis.h"

#include <algorithm>
#include <deque>
#include <unordered_map>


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
		m_vFlags.clear();
		m_vXrefs.clear();
		m_vXrefsFrom.clear();
		m_vFunctions.clear();
		m_vChunks.clear();
		m_sStats = MX_STATS();
		try {
			m_iInput = std::move( _iInput );
			if ( m_iInput.vBytes.size() > MX_AV_MAX_SIZE ) {
				m_iInput = MX_INPUT();
				return false;
			}
			m_iInput.vReadable.resize( m_iInput.vBytes.size(), 0 );
			if ( m_iInput.vBytes.size() && m_iInput.ui64Base + (m_iInput.vBytes.size() - 1) < m_iInput.ui64Base ) {
				m_iInput = MX_INPUT();
				return false;
			}
			m_vFlags.assign( m_iInput.vBytes.size(), 0 );
			for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
				if ( m_iInput.vReadable[I] ) {
					m_vFlags[I] = MX_F_READABLE;
					++m_sStats.ui64Readable;
				}
			}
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
			return true;
		}
		catch ( ... ) {
			m_iInput = MX_INPUT();
			m_vFlags.clear();
			m_vXrefs.clear();
			m_vXrefsFrom.clear();
			m_vFunctions.clear();
			m_vChunks.clear();
			m_sStats = MX_STATS();
			return false;
		}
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
			if ( m_vFlags[I] & (MX_F_CODE_START | MX_F_CODE | MX_F_WORD) ) { return false; }
			const uint64_t ui64Addr = Base() + I;
			if ( ui64Addr >= m_iInput.ui64TrustFirst && ui64Addr < m_iInput.ui64TrustEnd ) { return false; }
			if ( I && (m_vFlags[I-1] & MX_F_WORD) ) { return false; }
		}
		try {
			m_iInput.vBytes = _vBytes;
		}
		catch ( ... ) { return false; }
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
		return _dbDecoder.Decode( ui8Bytes, sGot, dcContext, _ui8Level, _diInstruction );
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
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( eEntry.ui64Address == _ui64Address && eEntry.ui8Kind != MX_EK_OTHER ) { return eEntry.ui8Kind; }
		}
		return MX_EK_NONE;
	}

	/**
	 * Gets the kind of vector at an address.
	 *
	 * \param _ui64Address The address of the vector.
	 * \return Returns an MX_ENTRY_KINDS value (MX_EK_NONE if the address is not a vector).
	 **/
	uint8_t CDisasmAnalysis::VectorAt( uint64_t _ui64Address ) const {
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( eEntry.ui64Vector == _ui64Address ) { return eEntry.ui8Kind; }
		}
		return MX_EK_NONE;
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
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( eEntry.ui64Vector != UINT64_MAX && Readable( eEntry.ui64Vector ) && Readable( eEntry.ui64Vector + 1 ) ) {
				AddFlag( eEntry.ui64Vector, MX_F_DATA | MX_F_WORD );
				AddFlag( eEntry.ui64Vector + 1, MX_F_DATA );
				MX_XREF xRef;
				xRef.ui64From = eEntry.ui64Vector;
				xRef.ui64To = eEntry.ui64Address;
				xRef.ui8Kind = MX_XK_VECTOR;
				m_vXrefs.push_back( xRef );
			}
		}
		for ( const auto & eEntry : m_iInput.vEntries ) {
			if ( !Readable( eEntry.ui64Address ) ) { continue; }
			AddFlag( eEntry.ui64Address, MX_F_ENTRY | MX_F_FUNCTION | MX_F_LABEL );
			dQueue.push_back( eEntry.ui64Address );
		}
		for ( const auto & oOver : m_iInput.mOverrides ) {
			if ( oOver.second == MX_O_FUNCTION ) {
				AddFlag( oOver.first, MX_F_FUNCTION | MX_F_LABEL );
				dQueue.push_back( oOver.first );
			}
			else if ( oOver.second == MX_O_CODE ) {
				AddFlag( oOver.first, MX_F_LABEL );
				dQueue.push_back( oOver.first );
			}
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
		auto fXref = [&]( uint64_t _ui64From, uint64_t _ui64To, uint8_t _ui8Kind, bool _bIndexed ) {
			MX_XREF xRef;
			xRef.ui64From = _ui64From;
			xRef.ui64To = _ui64To;
			xRef.ui8Kind = _ui8Kind;
			xRef.bIndexed = _bIndexed;
			m_vXrefs.push_back( xRef );
			AddFlag( _ui64To, MX_F_LABEL );
		};

		MX_DIS_INSTRUCTION diInstr;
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
			while ( true ) {
				if ( !Readable( ui64Addr ) ) { break; }
				const uint8_t ui8Flags = Flags( ui64Addr );
				if ( ui8Flags & MX_F_CODE_START ) { break; }
				if ( ui8Flags & (MX_F_CODE | MX_F_DATA) ) {
					++m_sStats.ui64Conflicts;
					break;
				}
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

				for ( uint8_t I = 0; I < diInstr.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
					const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
					if ( doOp.ui8Kind != MX_DOK_MEMORY ) { continue; }
					const MX_DIS_MEMORY & dmMem = doOp.mMemory;
					const bool bIndexed = (dmMem.ui32Flags & MX_DMF_INDEX) != 0;
					const uint64_t ui64Target = (dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN) ? dmMem.ui64Address : uint64_t( dmMem.i64Displacement );
					if ( !(dmMem.ui32Flags & (MX_DMF_ADDRESS_KNOWN | MX_DMF_DISPLACEMENT)) ) { continue; }
					uint8_t ui8Kind = MX_XK_READ;
					if ( (dmMem.ui32Flags & MX_DMF_INDIRECT) || diInstr.ui8Flow == MX_DFL_JUMP ) { ui8Kind = MX_XK_POINTER; }
					else if ( doOp.ui8Access == MX_DAS_WRITE ) { ui8Kind = MX_XK_WRITE; }
					else if ( doOp.ui8Access == MX_DAS_READ_WRITE ) { ui8Kind = MX_XK_READ_WRITE; }
					fXref( ui64Addr, ui64Target, ui8Kind, bIndexed );
				}

				const uint64_t ui64Next = diInstr.ui64NextAddress;
				bool bContinue = false;
				switch ( diInstr.ui8Flow ) {
					case MX_DFL_NONE : {
						bContinue = true;
						break;
					}
					case MX_DFL_JUMP_COND : {
						bTrusted = false;
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
							fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_BRANCH, false );
							dQueue.push_back( diInstr.ui64Targets[I] );
						}
						bContinue = true;
						break;
					}
					case MX_DFL_JUMP : {
						if ( diInstr.ui8TargetCount ) {
							for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
								fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_JUMP, false );
								dQueue.push_back( diInstr.ui64Targets[I] );
							}
						}
						else if ( diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
							(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) ) {
							const uint64_t ui64Ptr = diInstr.oOperands[0].mMemory.ui64Address;
							const uint64_t ui64Hi = (diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_WRAPS_PAGE) ? (ui64Ptr & ~uint64_t( 0xFF )) : ui64Ptr + 1;
							if ( ui64Ptr >= m_iInput.ui64TrustFirst && ui64Ptr < m_iInput.ui64TrustEnd && ui64Hi >= m_iInput.ui64TrustFirst && ui64Hi < m_iInput.ui64TrustEnd &&
								Readable( ui64Ptr ) && Readable( ui64Hi ) ) {
								const uint64_t ui64Target = uint64_t( m_iInput.vBytes[size_t( ui64Ptr - Base() )] ) | (uint64_t( m_iInput.vBytes[size_t( ui64Hi - Base() )] ) << 8);
								fXref( ui64Addr, ui64Target, MX_XK_INDIRECT, false );
								dQueue.push_back( ui64Target );
							}
						}
						break;
					}
					case MX_DFL_CALL : {
						bTrusted = false;
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
							fXref( ui64Addr, diInstr.ui64Targets[I], MX_XK_CALL, false );
							AddFlag( diInstr.ui64Targets[I], MX_F_FUNCTION );
							dQueue.push_back( diInstr.ui64Targets[I] );
						}
						bContinue = true;
						break;
					}
					default : { break; }
				}
				if ( !bContinue || ui64Next <= ui64Addr ) { break; }
				ui64Addr = ui64Next;
			}
		}
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( (m_vFlags[I] & MX_F_FUNCTION) && !(m_vFlags[I] & MX_F_CODE_START) ) { m_vFlags[I] &= uint8_t( ~MX_F_FUNCTION ); }
		}
	}

	/**
	 * Finds the instructions of each function.
	 *
	 * \param _dbDecoder The decoder.
	 **/
	void CDisasmAnalysis::BuildFunctions( const CDisassemblerBase &_dbDecoder ) {
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( (m_vFlags[I] & (MX_F_FUNCTION | MX_F_CODE_START)) == (MX_F_FUNCTION | MX_F_CODE_START) ) {
				MX_FUNCTION fFunc;
				fFunc.ui64Start = Base() + I;
				fFunc.ui64End = fFunc.ui64Start;
				fFunc.ui8Entry = EntryAt( fFunc.ui64Start );
				m_vFunctions.push_back( fFunc );
			}
		}
		std::unordered_map<uint64_t, uint32_t> umOwner;
		std::unordered_map<uint64_t, uint8_t> umSize;
		std::vector<uint64_t> vStack;
		MX_DIS_INSTRUCTION diInstr;
		for ( uint32_t F = 0; F < uint32_t( m_vFunctions.size() ); ++F ) {
			MX_FUNCTION & fFunc = m_vFunctions[F];
			vStack.clear();
			vStack.push_back( fFunc.ui64Start );
			while ( !vStack.empty() ) {
				const uint64_t ui64Addr = vStack.back();
				vStack.pop_back();
				if ( !(Flags( ui64Addr ) & MX_F_CODE_START) ) { continue; }
				if ( umOwner.count( ui64Addr ) ) { continue; }
				if ( ui64Addr != fFunc.ui64Start && (Flags( ui64Addr ) & MX_F_FUNCTION) ) { continue; }
				Decode( _dbDecoder, ui64Addr, MX_DDL_INFO, diInstr );
				if ( !diInstr.ui8Size ) { continue; }
				umOwner[ui64Addr] = F;
				umSize[ui64Addr] = diInstr.ui8Size;
				++fFunc.ui32Instructions;
				fFunc.ui64End = std::max( fFunc.ui64End, ui64Addr + diInstr.ui8Size );
				switch ( diInstr.ui8Flow ) {
					case MX_DFL_NONE : {}
					case MX_DFL_CALL : {
						vStack.push_back( diInstr.ui64NextAddress );
						break;
					}
					case MX_DFL_JUMP_COND : {
						vStack.push_back( diInstr.ui64NextAddress );
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) { vStack.push_back( diInstr.ui64Targets[I] ); }
						break;
					}
					case MX_DFL_JUMP : {
						for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) { vStack.push_back( diInstr.ui64Targets[I] ); }
						break;
					}
					default : { break; }
				}
			}
		}
		for ( const auto & xRef : m_vXrefs ) {
			if ( xRef.ui8Kind != MX_XK_CALL ) { continue; }
			const uint32_t ui32F = FunctionStartingAt( xRef.ui64To );
			if ( ui32F != MX_AV_NO_FUNCTION ) { ++m_vFunctions[ui32F].ui32Callers; }
		}
		for ( size_t I = 0; I < m_vFlags.size(); ++I ) {
			if ( !(m_vFlags[I] & MX_F_CODE_START) ) { continue; }
			const uint64_t ui64Addr = Base() + I;
			auto aOwner = umOwner.find( ui64Addr );
			if ( aOwner == umOwner.end() ) { continue; }
			const uint64_t ui64End = ui64Addr + umSize[ui64Addr];
			if ( !m_vChunks.empty() && m_vChunks.back().ui32Function == aOwner->second && m_vChunks.back().ui64End == ui64Addr ) {
				m_vChunks.back().ui64End = ui64End;
			}
			else {
				MX_CHUNK cChunk;
				cChunk.ui64Start = ui64Addr;
				cChunk.ui64End = ui64End;
				cChunk.ui32Function = aOwner->second;
				m_vChunks.push_back( cChunk );
			}
		}
	}

}	// namespace mx
