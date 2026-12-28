#include "MXLsCodeInterpreter.h"

#include <algorithm>
#include <cstring>


namespace mx {

	CLsInterpreter::CLsInterpreter( const CLsLifter &_llLifter ) :
		m_pllLifter( &_llLifter ) {
		m_vRegs.assign( size_t( _llLifter.RegisterBytes() ), 0 );
	}

	/**
	 * Reads a varnode.
	 *
	 * \param _vVar The varnode.
	 * \param _vValue Receives the value.
	 * \return Returns false if the varnode cannot be read.
	 **/
	bool CLsInterpreter::Get( const CLsCode::MX_VARNODE &_vVar, CLsValue &_vValue ) {
		_vValue = CLsValue();
		if ( !_vVar.ui32Size || _vVar.ui32Size > CLsCode::MX_LS_MAX_BYTES ) { return false; }
		switch ( _vVar.ui8Space ) {
			case CLsCode::MX_LS_CONSTANT : {
				_vValue = CLsValue::FromU64( _vVar.ui64Offset );
				_vValue.Mask( _vVar.ui32Size );
				return true;
			}
			case CLsCode::MX_LS_REGISTER : {
				if ( _vVar.ui64Offset > m_vRegs.size() || m_vRegs.size() - _vVar.ui64Offset < _vVar.ui32Size ) { return false; }
				_vValue = CLsValue::FromBytes( &m_vRegs[size_t( _vVar.ui64Offset )], _vVar.ui32Size );
				return true;
			}
			case CLsCode::MX_LS_TEMP : {
				if ( _vVar.ui64Offset > m_vTemps.size() || m_vTemps.size() - _vVar.ui64Offset < _vVar.ui32Size ) { return false; }
				_vValue = CLsValue::FromBytes( &m_vTemps[size_t( _vVar.ui64Offset )], _vVar.ui32Size );
				return true;
			}
			case CLsCode::MX_LS_MEMORY : {}
			case CLsCode::MX_LS_IO : {
				uint8_t ui8Bytes[CLsCode::MX_LS_MAX_BYTES];
				if ( !m_peEnv || !m_peEnv->Read( _vVar.ui8Space, _vVar.ui64Offset, ui8Bytes, _vVar.ui32Size ) ) { return false; }
				_vValue = CLsValue::FromBytes( ui8Bytes, _vVar.ui32Size );
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Writes a varnode.
	 *
	 * \param _vVar The varnode.
	 * \param _vValue The value.
	 * \return Returns false if the varnode cannot be written.
	 **/
	bool CLsInterpreter::Set( const CLsCode::MX_VARNODE &_vVar, const CLsValue &_vValue ) {
		if ( !_vVar.ui32Size || _vVar.ui32Size > CLsCode::MX_LS_MAX_BYTES ) { return false; }
		switch ( _vVar.ui8Space ) {
			case CLsCode::MX_LS_REGISTER : {
				if ( _vVar.ui64Offset > m_vRegs.size() || m_vRegs.size() - _vVar.ui64Offset < _vVar.ui32Size ) { return false; }
				_vValue.ToBytes( &m_vRegs[size_t( _vVar.ui64Offset )], _vVar.ui32Size );
				return true;
			}
			case CLsCode::MX_LS_TEMP : {
				if ( _vVar.ui64Offset > m_vTemps.size() || m_vTemps.size() - _vVar.ui64Offset < _vVar.ui32Size ) { return false; }
				_vValue.ToBytes( &m_vTemps[size_t( _vVar.ui64Offset )], _vVar.ui32Size );
				return true;
			}
			case CLsCode::MX_LS_MEMORY : {}
			case CLsCode::MX_LS_IO : {
				uint8_t ui8Bytes[CLsCode::MX_LS_MAX_BYTES];
				_vValue.ToBytes( ui8Bytes, _vVar.ui32Size );
				return m_peEnv && m_peEnv->Write( _vVar.ui8Space, _vVar.ui64Offset, ui8Bytes, _vVar.ui32Size );
			}
			default : { return false; }
		}
	}

	/**
	 * Runs a translation.
	 *
	 * \param _tTranslation The translation.
	 * \param _eEnv The environment.
	 * \param _ui64Next Receives the address execution continues at (for MX_IR_NEXT, MX_IR_BRANCH, MX_IR_CALL, and MX_IR_RETURN).
	 * \param _psStop Receives the index of the operation that stopped the translation, or nullptr.
	 * \return Returns an MX_RESULTS value.
	 **/
	uint8_t CLsInterpreter::Execute( const CLsCode::MX_TRANSLATION &_tTranslation, CEnvironment &_eEnv, uint64_t &_ui64Next, size_t * _psStop ) {
		m_peEnv = &_eEnv;
		_ui64Next = _tTranslation.ui64Next;
		if ( _psStop ) { (*_psStop) = SIZE_MAX; }
		try {
			m_vTemps.assign( size_t( _tTranslation.ui32TempBytes ) + 8, 0 );
		}
		catch ( ... ) { return MX_IR_FAULT; }
		const std::vector<CLsCode::MX_OP> & vOps = _tTranslation.vOps;
		size_t sPc = 0;
		uint32_t ui32Steps = 0;
		CLsValue vIn[CLsCode::MX_LS_MAX_INPUTS];
		uint32_t ui32Sizes[CLsCode::MX_LS_MAX_INPUTS];
		auto fStop = [&]( uint8_t _ui8Result ) {
			if ( _psStop ) { (*_psStop) = sPc; }
			m_peEnv = nullptr;
			return _ui8Result;
		};
		while ( sPc < vOps.size() ) {
			if ( ++ui32Steps > MX_IL_MAX_STEPS ) { return fStop( MX_IR_LIMIT ); }
			const CLsCode::MX_OP & oOp = vOps[sPc];
			if ( oOp.ui8Opcode == CLsCode::MX_LO_INTRINSIC ) {
				if ( !_eEnv.Intrinsic( oOp, (*this) ) ) { return fStop( MX_IR_INTRINSIC ); }
				++sPc;
				continue;
			}
			const bool bFlowDest = CLsCode::IsFlow( oOp.ui8Opcode ) && (oOp.ui8Opcode == CLsCode::MX_LO_BRANCH || oOp.ui8Opcode == CLsCode::MX_LO_CBRANCH || oOp.ui8Opcode == CLsCode::MX_LO_CALL);
			for ( size_t I = 0; I < oOp.ui8Inputs; ++I ) {
				ui32Sizes[I] = oOp.vIn[I].ui32Size;
				if ( I == 0 && bFlowDest ) { continue; }
				if ( !Get( oOp.vIn[I], vIn[I] ) ) { return fStop( MX_IR_FAULT ); }
			}
			switch ( oOp.ui8Opcode ) {
				case CLsCode::MX_LO_LOAD : {
					uint8_t ui8Bytes[CLsCode::MX_LS_MAX_BYTES];
					if ( !oOp.vOut.Valid() || oOp.vOut.ui32Size > CLsCode::MX_LS_MAX_BYTES || !_eEnv.Read( oOp.ui8Space, vIn[0].Low(), ui8Bytes, oOp.vOut.ui32Size ) ) { return fStop( MX_IR_FAULT ); }
					if ( !Set( oOp.vOut, CLsValue::FromBytes( ui8Bytes, oOp.vOut.ui32Size ) ) ) { return fStop( MX_IR_FAULT ); }
					break;
				}
				case CLsCode::MX_LO_STORE : {
					uint8_t ui8Bytes[CLsCode::MX_LS_MAX_BYTES];
					if ( oOp.ui8Inputs < 2 ) { return fStop( MX_IR_FAULT ); }
					vIn[1].ToBytes( ui8Bytes, oOp.vIn[1].ui32Size );
					if ( !_eEnv.Write( oOp.ui8Space, vIn[0].Low(), ui8Bytes, oOp.vIn[1].ui32Size ) ) { return fStop( MX_IR_FAULT ); }
					break;
				}
				case CLsCode::MX_LO_BRANCH : {}
				case CLsCode::MX_LO_CBRANCH : {
					if ( oOp.ui8Opcode == CLsCode::MX_LO_CBRANCH && (oOp.ui8Inputs < 2 || vIn[1].IsZero()) ) { break; }
					if ( oOp.vIn[0].ui8Space == CLsCode::MX_LS_CONSTANT ) {
						const int64_t i64Target = int64_t( sPc ) + int64_t( oOp.vIn[0].ui64Offset );
						if ( i64Target < 0 || i64Target > int64_t( vOps.size() ) ) { return fStop( MX_IR_FAULT ); }
						sPc = size_t( i64Target );
						continue;
					}
					_ui64Next = oOp.vIn[0].ui64Offset;
					return fStop( MX_IR_BRANCH );
				}
				case CLsCode::MX_LO_BRANCHIND : {
					_ui64Next = vIn[0].Low();
					return fStop( MX_IR_BRANCH );
				}
				case CLsCode::MX_LO_CALL : {
					_ui64Next = oOp.vIn[0].ui64Offset;
					return fStop( MX_IR_CALL );
				}
				case CLsCode::MX_LO_CALLIND : {
					_ui64Next = vIn[0].Low();
					return fStop( MX_IR_CALL );
				}
				case CLsCode::MX_LO_RETURN : {
					_ui64Next = vIn[0].Low();
					return fStop( MX_IR_RETURN );
				}
				default : {
					CLsValue vOut;
					if ( !oOp.vOut.Valid() || !CLsValue::Evaluate( oOp.ui8Opcode, vIn, ui32Sizes, oOp.ui8Inputs, oOp.vOut.ui32Size, vOut ) ) { return fStop( MX_IR_FAULT ); }
					if ( !Set( oOp.vOut, vOut ) ) { return fStop( MX_IR_FAULT ); }
				}
			}
			++sPc;
		}
		m_peEnv = nullptr;
		return MX_IR_NEXT;
	}

}	// namespace mx
