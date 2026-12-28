#include "MXLsCode.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>


namespace mx {

	// == CLsCode.
	/**
	 * Makes a constant.
	 *
	 * \param _ui64Value The value.
	 * \param _ui32Size The size, in bytes.
	 * \return Returns the varnode.
	 **/
	CLsCode::MX_VARNODE CLsCode::Const( uint64_t _ui64Value, uint32_t _ui32Size ) {
		MX_VARNODE vRet;
		vRet.ui8Space = MX_LS_CONSTANT;
		vRet.ui32Size = _ui32Size;
		vRet.ui64Offset = (_ui32Size >= 8) ? _ui64Value : (_ui64Value & ((1ULL << (_ui32Size * 8)) - 1));
		return vRet;
	}

	/**
	 * Makes a register varnode.
	 *
	 * \param _ui64Offset The offset in the register space.
	 * \param _ui32Size The size, in bytes.
	 * \return Returns the varnode.
	 **/
	CLsCode::MX_VARNODE CLsCode::Reg( uint64_t _ui64Offset, uint32_t _ui32Size ) {
		MX_VARNODE vRet;
		vRet.ui8Space = MX_LS_REGISTER;
		vRet.ui32Size = _ui32Size;
		vRet.ui64Offset = _ui64Offset;
		return vRet;
	}

	/**
	 * Makes a varnode at a fixed memory address.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Size The size, in bytes.
	 * \return Returns the varnode.
	 **/
	CLsCode::MX_VARNODE CLsCode::Ram( uint64_t _ui64Address, uint32_t _ui32Size ) {
		MX_VARNODE vRet;
		vRet.ui8Space = MX_LS_MEMORY;
		vRet.ui32Size = _ui32Size;
		vRet.ui64Offset = _ui64Address;
		return vRet;
	}

	/**
	 * Gets the number of inputs an operation takes (or the least, for MX_LO_INTRINSIC and MX_LO_MULTIEQUAL).
	 *
	 * \param _ui8Opcode The MX_OPCODES value.
	 * \return Returns the number of inputs.
	 **/
	uint32_t CLsCode::InputCount( uint8_t _ui8Opcode ) {
		switch ( _ui8Opcode ) {
			case MX_LO_COPY : {}
			case MX_LO_LOAD : {}
			case MX_LO_BRANCH : {}
			case MX_LO_BRANCHIND : {}
			case MX_LO_CALL : {}
			case MX_LO_CALLIND : {}
			case MX_LO_RETURN : {}
			case MX_LO_INT_ZEXT : {}
			case MX_LO_INT_SEXT : {}
			case MX_LO_INT_NEG : {}
			case MX_LO_INT_NOT : {}
			case MX_LO_BOOL_NOT : {}
			case MX_LO_FLOAT_NAN : {}
			case MX_LO_FLOAT_NEG : {}
			case MX_LO_FLOAT_ABS : {}
			case MX_LO_FLOAT_SQRT : {}
			case MX_LO_FLOAT_INT2FLOAT : {}
			case MX_LO_FLOAT_FLOAT2FLOAT : {}
			case MX_LO_FLOAT_TRUNC : {}
			case MX_LO_FLOAT_CEIL : {}
			case MX_LO_FLOAT_FLOOR : {}
			case MX_LO_FLOAT_ROUND : {}
			case MX_LO_POPCOUNT : {}
			case MX_LO_LZCOUNT : { return 1; }
			case MX_LO_INTRINSIC : {}
			case MX_LO_MULTIEQUAL : { return 0; }
			default : { return 2; }
		}
	}

	/**
	 * Gets the name of a shared intrinsic.
	 *
	 * \param _ui32Intrinsic The MX_SHARED_INTRINSICS value.
	 * \return Returns the name, or an empty string.
	 **/
	std::wstring CLsCode::SharedIntrinsicName( uint32_t _ui32Intrinsic ) {
		switch ( _ui32Intrinsic ) {
			case MX_LI_UNSUPPORTED : { return _DEC_WS_3AF1B434_unsupported; }
			case MX_LI_HALT : { return _DEC_WS_08E33069_halt; }
			case MX_LI_TRAP : { return _DEC_WS_BE8F7F33_trap; }
			case MX_LI_DIVIDE_ERROR : { return _DEC_WS_9B87C7C8_divide_error; }
			case MX_LI_INTERRUPT : { return _DEC_WS_FBFF46D9_interrupt; }
			case MX_LI_UNDEFINED : { return _DEC_WS_FEDC304F_undefined; }
			default : { return std::wstring(); }
		}
	}


	// == CLsLifter.
	/**
	 * Gets the name of a part of the register space.
	 *
	 * \param _vVar The register varnode.
	 * \return Returns the name (a parent name with a byte range if the part has no name of its own).
	 **/
	std::wstring CLsLifter::RegisterName( const CLsCode::MX_VARNODE &_vVar ) const {
		const size_t sParent = ParentOf( _vVar );
		std::wstring wsRet;
		if ( sParent == SIZE_MAX ) {
			wsRet.push_back( L'r' );
			CLsPrinter::Hex( wsRet, _vVar.ui64Offset );
			wsRet.push_back( L':' );
			wsRet += std::to_wstring( _vVar.ui32Size );
			return wsRet;
		}
		const CLsCode::MX_REGISTER & rReg = Registers()[sParent];
		wsRet = rReg.wsName;
		if ( rReg.ui64Offset != _vVar.ui64Offset || rReg.ui32Size != _vVar.ui32Size ) {
			wsRet.push_back( L'[' );
			wsRet += std::to_wstring( _vVar.ui64Offset - rReg.ui64Offset );
			wsRet.push_back( L':' );
			wsRet += std::to_wstring( _vVar.ui32Size );
			wsRet.push_back( L']' );
		}
		return wsRet;
	}

	/**
	 * Gets the size of the register space.
	 *
	 * \return Returns the size, in bytes.
	 **/
	uint64_t CLsLifter::RegisterBytes() const {
		uint64_t ui64Ret = 0;
		for ( const auto & rReg : Registers() ) { ui64Ret = std::max( ui64Ret, rReg.ui64Offset + rReg.ui32Size ); }
		return ui64Ret;
	}

	/**
	 * Finds the full register (or flag) that holds a part of the register space.
	 *
	 * \param _vVar The register varnode.
	 * \return Returns the index in Registers(), or SIZE_MAX.
	 **/
	size_t CLsLifter::ParentOf( const CLsCode::MX_VARNODE &_vVar ) const {
		if ( _vVar.ui8Space != CLsCode::MX_LS_REGISTER ) { return SIZE_MAX; }
		const std::vector<CLsCode::MX_REGISTER> & vRegs = Registers();
		auto aIt = std::upper_bound( vRegs.begin(), vRegs.end(), _vVar.ui64Offset, []( uint64_t _ui64O, const CLsCode::MX_REGISTER &_rR ) { return _ui64O < _rR.ui64Offset; } );
		if ( aIt == vRegs.begin() ) { return SIZE_MAX; }
		--aIt;
		if ( _vVar.ui64Offset + _vVar.ui32Size > aIt->ui64Offset + aIt->ui32Size ) { return SIZE_MAX; }
		return size_t( aIt - vRegs.begin() );
	}


	// == CLsBuilder.
	CLsBuilder::CLsBuilder( CLsCode::MX_TRANSLATION &_tTranslation, uint64_t _ui64Address, uint64_t _ui64Next ) :
		m_ptTranslation( &_tTranslation ),
		m_ui64Address( _ui64Address ),
		m_ui64Next( _ui64Next ) {
		_tTranslation.vOps.clear();
		_tTranslation.ui64Address = _ui64Address;
		_tTranslation.ui64Next = _ui64Next;
		_tTranslation.ui32TempBytes = 0;
		_tTranslation.bExact = true;
	}

	/**
	 * Makes a new temporary.
	 *
	 * \param _ui32Size The size, in bytes.
	 * \return Returns the varnode.
	 **/
	CLsCode::MX_VARNODE CLsBuilder::Temp( uint32_t _ui32Size ) {
		CLsCode::MX_VARNODE vRet;
		vRet.ui8Space = CLsCode::MX_LS_TEMP;
		vRet.ui32Size = _ui32Size;
		vRet.ui64Offset = m_ptTranslation->ui32TempBytes;
		m_ptTranslation->ui32TempBytes += std::max<uint32_t>( (_ui32Size + 7) & ~7U, 8 );
		return vRet;
	}

	/**
	 * Appends an operation.
	 *
	 * \param _ui8Opcode The MX_OPCODES value.
	 * \param _vOut The output (invalid for none).
	 * \param _vA The first input.
	 * \param _vB The second input.
	 * \param _vC The third input.
	 * \return Returns the index of the operation.
	 **/
	size_t CLsBuilder::Op( uint8_t _ui8Opcode, const CLsCode::MX_VARNODE &_vOut, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB, const CLsCode::MX_VARNODE &_vC ) {
		CLsCode::MX_OP oOp;
		oOp.ui8Opcode = _ui8Opcode;
		oOp.vOut = _vOut;
		oOp.ui64Address = m_ui64Address;
		const CLsCode::MX_VARNODE * pvIn[3] = { &_vA, &_vB, &_vC };
		for ( size_t I = 0; I < 3 && pvIn[I]->Valid(); ++I ) { oOp.vIn[oOp.ui8Inputs++] = (*pvIn[I]); }
		m_ptTranslation->vOps.push_back( oOp );
		return m_ptTranslation->vOps.size() - 1;
	}

	/**
	 * Appends an operation with one input and a new temporary output.
	 *
	 * \param _ui8Opcode The MX_OPCODES value.
	 * \param _ui32Size The size of the output.
	 * \param _vA The input.
	 * \return Returns the output.
	 **/
	CLsCode::MX_VARNODE CLsBuilder::Unary( uint8_t _ui8Opcode, uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vA ) {
		const CLsCode::MX_VARNODE vOut = Temp( _ui32Size );
		Op( _ui8Opcode, vOut, _vA );
		return vOut;
	}

	/**
	 * Appends an operation with two inputs and a new temporary output.
	 *
	 * \param _ui8Opcode The MX_OPCODES value.
	 * \param _ui32Size The size of the output.
	 * \param _vA The first input.
	 * \param _vB The second input.
	 * \return Returns the output.
	 **/
	CLsCode::MX_VARNODE CLsBuilder::Binary( uint8_t _ui8Opcode, uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB ) {
		const CLsCode::MX_VARNODE vOut = Temp( _ui32Size );
		Op( _ui8Opcode, vOut, _vA, _vB );
		return vOut;
	}

	/**
	 * Appends a copy.
	 *
	 * \param _vOut The output.
	 * \param _vIn The input.
	 **/
	void CLsBuilder::Copy( const CLsCode::MX_VARNODE &_vOut, const CLsCode::MX_VARNODE &_vIn ) {
		if ( _vOut == _vIn ) { return; }
		Op( CLsCode::MX_LO_COPY, _vOut, _vIn );
	}

	/**
	 * Appends a load into a new temporary.
	 *
	 * \param _ui32Size The size of the value.
	 * \param _vAddress The address.
	 * \param _ui8Space The space (MX_LS_MEMORY or MX_LS_IO).
	 * \return Returns the value.
	 **/
	CLsCode::MX_VARNODE CLsBuilder::Load( uint32_t _ui32Size, const CLsCode::MX_VARNODE &_vAddress, uint8_t _ui8Space ) {
		const CLsCode::MX_VARNODE vOut = Temp( _ui32Size );
		const size_t sOp = Op( CLsCode::MX_LO_LOAD, vOut, _vAddress );
		m_ptTranslation->vOps[sOp].ui8Space = _ui8Space;
		return vOut;
	}

	/**
	 * Appends a store.
	 *
	 * \param _vAddress The address.
	 * \param _vValue The value.
	 * \param _ui8Space The space (MX_LS_MEMORY or MX_LS_IO).
	 **/
	void CLsBuilder::Store( const CLsCode::MX_VARNODE &_vAddress, const CLsCode::MX_VARNODE &_vValue, uint8_t _ui8Space ) {
		const size_t sOp = Op( CLsCode::MX_LO_STORE, CLsCode::MX_VARNODE(), _vAddress, _vValue );
		m_ptTranslation->vOps[sOp].ui8Space = _ui8Space;
	}

	/**
	 * Appends an intrinsic.
	 *
	 * \param _ui32Intrinsic The intrinsic.
	 * \param _vOut The output (invalid for none).
	 * \param _vInputs The inputs (at most CLsCode::MX_LS_MAX_INPUTS are kept).
	 * \return Returns the index of the operation.
	 **/
	size_t CLsBuilder::Intrinsic( uint32_t _ui32Intrinsic, const CLsCode::MX_VARNODE &_vOut, const std::vector<CLsCode::MX_VARNODE> &_vInputs ) {
		CLsCode::MX_OP oOp;
		oOp.ui8Opcode = CLsCode::MX_LO_INTRINSIC;
		oOp.ui32Intrinsic = _ui32Intrinsic;
		oOp.vOut = _vOut;
		oOp.ui64Address = m_ui64Address;
		for ( const auto & vIn : _vInputs ) {
			if ( oOp.ui8Inputs >= CLsCode::MX_LS_MAX_INPUTS ) {
				Inexact();
				break;
			}
			if ( vIn.Valid() ) { oOp.vIn[oOp.ui8Inputs++] = vIn; }
		}
		m_ptTranslation->vOps.push_back( oOp );
		return m_ptTranslation->vOps.size() - 1;
	}

	/**
	 * Makes a label within the instruction (bound later with Bind()).
	 *
	 * \return Returns the label.
	 **/
	size_t CLsBuilder::Label() {
		m_vLabels.push_back( SIZE_MAX );
		return m_vLabels.size() - 1;
	}

	/**
	 * Binds a label to the next operation.
	 *
	 * \param _sLabel The label.
	 **/
	void CLsBuilder::Bind( size_t _sLabel ) {
		if ( _sLabel < m_vLabels.size() ) { m_vLabels[_sLabel] = m_ptTranslation->vOps.size(); }
	}

	/**
	 * Appends a branch to a label.
	 *
	 * \param _sLabel The label.
	 **/
	void CLsBuilder::Goto( size_t _sLabel ) {
		m_vFixups.emplace_back( Op( CLsCode::MX_LO_BRANCH, CLsCode::MX_VARNODE(), CLsCode::Const( 0, 8 ) ), _sLabel );
	}

	/**
	 * Appends a conditional branch to a label.
	 *
	 * \param _sLabel The label.
	 * \param _vCond The condition.
	 **/
	void CLsBuilder::GotoIf( size_t _sLabel, const CLsCode::MX_VARNODE &_vCond ) {
		m_vFixups.emplace_back( Op( CLsCode::MX_LO_CBRANCH, CLsCode::MX_VARNODE(), CLsCode::Const( 0, 8 ), _vCond ), _sLabel );
	}

	/**
	 * Resolves the labels.  Call once, after the last operation.
	 **/
	void CLsBuilder::Finish() {
		for ( const auto & pFix : m_vFixups ) {
			const size_t sTarget = (pFix.second < m_vLabels.size() && m_vLabels[pFix.second] != SIZE_MAX) ? m_vLabels[pFix.second] : m_ptTranslation->vOps.size();
			m_ptTranslation->vOps[pFix.first].vIn[0] = CLsCode::Const( uint64_t( int64_t( sTarget ) - int64_t( pFix.first ) ), 8 );
		}
		m_vFixups.clear();
	}


	// == CLsPrinter.
	/**
	 * Gets a word.
	 *
	 * \param _ui32Word The MX_WORDS value.
	 * \return Returns the word.
	 **/
	const std::wstring & CLsPrinter::Word( uint32_t _ui32Word ) {
		static const std::vector<std::wstring> vWords = {
			_DEC_WS_52605C80_goto, _DEC_WS_5137067C_if, _DEC_WS_CC8E2F3E_call, _DEC_WS_A79E3F0F_return, _DEC_WS_DB54D0F4_zext, _DEC_WS_A65C9F7E_sext, _DEC_WS_F88F0434_carry, _DEC_WS_02D92DE5_scarry, _DEC_WS_A4F51CDB_sborrow,
			_DEC_WS_FC55CC4B_popcount, _DEC_WS_38386437_lzcount, _DEC_WS_9E262641_concat, _DEC_WS_6BE42981_nan, _DEC_WS_B61CFAF0_fneg, _DEC_WS_E8DBFF77_fabs, _DEC_WS_479C7C58_sqrt, _DEC_WS_C9A55E95_float,
			_DEC_WS_5C710C54_fconvert, _DEC_WS_76B90575_trunc, _DEC_WS_B6F073A7_ceil, _DEC_WS_BE45D62E_floor, _DEC_WS_C5EEEA34_round, _DEC_WS_32FA8911_phi, _DEC_WS_28EBBED8_io,
		};
		static const std::wstring wsEmpty;
		return _ui32Word < vWords.size() ? vWords[_ui32Word] : wsEmpty;
	}

	/**
	 * Appends a hexadecimal number (0x1F).
	 *
	 * \param _wsOut The text to append to.
	 * \param _ui64Value The value.
	 **/
	void CLsPrinter::Hex( std::wstring &_wsOut, uint64_t _ui64Value ) {
		_wsOut.push_back( L'0' );
		_wsOut.push_back( L'x' );
		int iDigits = 1;
		while ( iDigits < 16 && (_ui64Value >> (iDigits * 4)) ) { ++iDigits; }
		for ( int I = iDigits; I--; ) {
			const uint32_t ui32D = uint32_t( (_ui64Value >> (I * 4)) & 0xF );
			_wsOut.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
		}
	}

	/**
	 * Appends a branch to a block of a function as text ("goto B3" or "if c goto B3").
	 *
	 * \param _oOp The BRANCH or CBRANCH operation.
	 * \param _ui32Block The index of the destination block.
	 * \param _plLifter The lifter used to name registers, or nullptr.
	 * \param _wsOut The text to append to.
	 **/
	void CLsPrinter::BlockBranch( const CLsCode::MX_OP &_oOp, uint32_t _ui32Block, const CLsLifter * _plLifter, std::wstring &_wsOut ) {
		if ( _oOp.ui8Opcode == CLsCode::MX_LO_CBRANCH && _oOp.ui8Inputs > 1 ) {
			_wsOut += Word( MX_W_IF );
			_wsOut.push_back( L' ' );
			Varnode( _oOp.vIn[1], _plLifter, _wsOut );
			_wsOut.push_back( L' ' );
		}
		_wsOut += Word( MX_W_GOTO );
		_wsOut.push_back( L' ' );
		_wsOut.push_back( L'B' );
		_wsOut += std::to_wstring( _ui32Block );
	}

	/**
	 * Writes a varnode.
	 *
	 * \param _vVar The varnode.
	 * \param _plLifter The lifter (for register names), or nullptr.
	 * \param _wsOut Receives the text (appended).
	 **/
	void CLsPrinter::Varnode( const CLsCode::MX_VARNODE &_vVar, const CLsLifter * _plLifter, std::wstring &_wsOut ) {
		switch ( _vVar.ui8Space ) {
			case CLsCode::MX_LS_CONSTANT : {
				Hex( _wsOut, _vVar.ui64Offset );
				break;
			}
			case CLsCode::MX_LS_REGISTER : {
				if ( _plLifter ) { _wsOut += _plLifter->RegisterName( _vVar ); }
				else {
					_wsOut.push_back( L'r' );
					Hex( _wsOut, _vVar.ui64Offset );
				}
				break;
			}
			case CLsCode::MX_LS_TEMP : {
				_wsOut.push_back( L't' );
				_wsOut += std::to_wstring( _vVar.ui64Offset / 8 );
				break;
			}
			case CLsCode::MX_LS_MEMORY : {}
			case CLsCode::MX_LS_IO : {
				if ( _vVar.ui8Space == CLsCode::MX_LS_IO ) { _wsOut += Word( MX_W_IO ); }
				_wsOut.push_back( L'[' );
				Hex( _wsOut, _vVar.ui64Offset );
				_wsOut.push_back( L']' );
				break;
			}
			default : {
				_wsOut.push_back( L'?' );
			}
		}
		if ( _vVar.ui32Version ) {
			_wsOut.push_back( L'.' );
			_wsOut += std::to_wstring( _vVar.ui32Version );
		}
		if ( _vVar.ui8Space != CLsCode::MX_LS_REGISTER || !_plLifter ) {
			_wsOut.push_back( L':' );
			_wsOut += std::to_wstring( _vVar.ui32Size );
		}
	}

	/**
	 * Writes an operation.
	 *
	 * \param _oOp The operation.
	 * \param _plLifter The lifter (for register and intrinsic names), or nullptr.
	 * \param _wsOut Receives the text (appended).
	 **/
	void CLsPrinter::Op( const CLsCode::MX_OP &_oOp, const CLsLifter * _plLifter, std::wstring &_wsOut ) {
		auto fVar = [&]( size_t _sIdx ) {
			if ( _sIdx < _oOp.ui8Inputs ) { Varnode( _oOp.vIn[_sIdx], _plLifter, _wsOut ); }
			else { _wsOut.push_back( L'?' ); }
		};
		auto fCall = [&]( const std::wstring &_wsName, size_t _sFirst ) {
			_wsOut += _wsName;
			_wsOut.push_back( L'(' );
			for ( size_t I = _sFirst; I < _oOp.ui8Inputs; ++I ) {
				if ( I != _sFirst ) {
					_wsOut.push_back( L',' );
					_wsOut.push_back( L' ' );
				}
				fVar( I );
			}
			_wsOut.push_back( L')' );
		};
		auto fInfix = [&]( const wchar_t * _pwcOp ) {
			fVar( 0 );
			_wsOut.push_back( L' ' );
			_wsOut += _pwcOp;
			_wsOut.push_back( L' ' );
			fVar( 1 );
		};
		auto fDest = [&]( size_t _sIdx ) {
			const CLsCode::MX_VARNODE & vDst = _oOp.vIn[_sIdx];
			if ( vDst.ui8Space == CLsCode::MX_LS_CONSTANT ) {
				_wsOut.push_back( L'@' );
				const int64_t i64Rel = int64_t( vDst.ui64Offset );
				_wsOut.push_back( i64Rel < 0 ? L'-' : L'+' );
				_wsOut += std::to_wstring( i64Rel < 0 ? -i64Rel : i64Rel );
			}
			else if ( vDst.ui8Space == CLsCode::MX_LS_MEMORY ) { Hex( _wsOut, vDst.ui64Offset ); }
			else {
				_wsOut.push_back( L'*' );
				fVar( _sIdx );
			}
		};
		if ( _oOp.vOut.Valid() ) {
			Varnode( _oOp.vOut, _plLifter, _wsOut );
			_wsOut.push_back( L' ' );
			_wsOut.push_back( L'=' );
			_wsOut.push_back( L' ' );
		}
		std::wstring wsTmp;
		switch ( _oOp.ui8Opcode ) {
			case CLsCode::MX_LO_COPY : { fVar( 0 ); break; }
			case CLsCode::MX_LO_LOAD : {
				if ( _oOp.ui8Space == CLsCode::MX_LS_IO ) { _wsOut += Word( MX_W_IO ); }
				_wsOut.push_back( L'[' );
				fVar( 0 );
				_wsOut.push_back( L']' );
				break;
			}
			case CLsCode::MX_LO_STORE : {
				if ( _oOp.ui8Space == CLsCode::MX_LS_IO ) { _wsOut += Word( MX_W_IO ); }
				_wsOut.push_back( L'[' );
				fVar( 0 );
				_wsOut.push_back( L']' );
				_wsOut.push_back( L' ' );
				_wsOut.push_back( L'=' );
				_wsOut.push_back( L' ' );
				fVar( 1 );
				break;
			}
			case CLsCode::MX_LO_BRANCH : {}
			case CLsCode::MX_LO_BRANCHIND : {
				_wsOut += Word( MX_W_GOTO );
				_wsOut.push_back( L' ' );
				fDest( 0 );
				break;
			}
			case CLsCode::MX_LO_CBRANCH : {
				_wsOut += Word( MX_W_IF );
				_wsOut.push_back( L' ' );
				fVar( 1 );
				_wsOut.push_back( L' ' );
				_wsOut += Word( MX_W_GOTO );
				_wsOut.push_back( L' ' );
				fDest( 0 );
				break;
			}
			case CLsCode::MX_LO_CALL : {}
			case CLsCode::MX_LO_CALLIND : {
				_wsOut += Word( MX_W_CALL );
				_wsOut.push_back( L' ' );
				fDest( 0 );
				break;
			}
			case CLsCode::MX_LO_RETURN : {
				_wsOut += Word( MX_W_RETURN );
				_wsOut.push_back( L' ' );
				fVar( 0 );
				break;
			}
			default : {}
		}
		if ( _oOp.ui8Opcode < CLsCode::MX_LO_INT_EQUAL ) { return; }
		switch ( _oOp.ui8Opcode ) {
			case CLsCode::MX_LO_INT_EQUAL : { wsTmp = { L'=', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_NOTEQUAL : { wsTmp = { L'!', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SLESS : { wsTmp = { L's', L'<' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SLESSEQUAL : { wsTmp = { L's', L'<', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_LESS : { wsTmp = { L'<' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_LESSEQUAL : { wsTmp = { L'<', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_ZEXT : { fCall( Word( MX_W_ZEXT ), 0 ); break; }
			case CLsCode::MX_LO_INT_SEXT : { fCall( Word( MX_W_SEXT ), 0 ); break; }
			case CLsCode::MX_LO_INT_ADD : { wsTmp = { L'+' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SUB : { wsTmp = { L'-' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_CARRY : { fCall( Word( MX_W_CARRY ), 0 ); break; }
			case CLsCode::MX_LO_INT_SCARRY : { fCall( Word( MX_W_SCARRY ), 0 ); break; }
			case CLsCode::MX_LO_INT_SBORROW : { fCall( Word( MX_W_SBORROW ), 0 ); break; }
			case CLsCode::MX_LO_INT_NEG : { _wsOut.push_back( L'-' ); fVar( 0 ); break; }
			case CLsCode::MX_LO_INT_NOT : { _wsOut.push_back( L'~' ); fVar( 0 ); break; }
			case CLsCode::MX_LO_INT_XOR : { wsTmp = { L'^' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_AND : { wsTmp = { L'&' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_OR : { wsTmp = { L'|' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_LEFT : { wsTmp = { L'<', L'<' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_RIGHT : { wsTmp = { L'>', L'>' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SRIGHT : { wsTmp = { L's', L'>', L'>' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_MULT : { wsTmp = { L'*' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_DIV : { wsTmp = { L'/' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SDIV : { wsTmp = { L's', L'/' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_REM : { wsTmp = { L'%' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_INT_SREM : { wsTmp = { L's', L'%' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_BOOL_NOT : { _wsOut.push_back( L'!' ); fVar( 0 ); break; }
			case CLsCode::MX_LO_BOOL_XOR : { wsTmp = { L'^', L'^' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_BOOL_AND : { wsTmp = { L'&', L'&' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_BOOL_OR : { wsTmp = { L'|', L'|' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_EQUAL : { wsTmp = { L'f', L'=', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_NOTEQUAL : { wsTmp = { L'f', L'!', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_LESS : { wsTmp = { L'f', L'<' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_LESSEQUAL : { wsTmp = { L'f', L'<', L'=' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_NAN : { fCall( Word( MX_W_NAN ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_ADD : { wsTmp = { L'f', L'+' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_SUB : { wsTmp = { L'f', L'-' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_MULT : { wsTmp = { L'f', L'*' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_DIV : { wsTmp = { L'f', L'/' }; fInfix( wsTmp.c_str() ); break; }
			case CLsCode::MX_LO_FLOAT_NEG : { fCall( Word( MX_W_FNEG ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_ABS : { fCall( Word( MX_W_FABS ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_SQRT : { fCall( Word( MX_W_SQRT ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_INT2FLOAT : { fCall( Word( MX_W_FLOAT ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_FLOAT2FLOAT : { fCall( Word( MX_W_FCONVERT ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_TRUNC : { fCall( Word( MX_W_TRUNC ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_CEIL : { fCall( Word( MX_W_CEIL ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_FLOOR : { fCall( Word( MX_W_FLOOR ), 0 ); break; }
			case CLsCode::MX_LO_FLOAT_ROUND : { fCall( Word( MX_W_ROUND ), 0 ); break; }
			case CLsCode::MX_LO_PIECE : { fCall( Word( MX_W_CONCAT ), 0 ); break; }
			case CLsCode::MX_LO_SUBPIECE : {
				fVar( 0 );
				_wsOut.push_back( L'[' );
				_wsOut += std::to_wstring( _oOp.ui8Inputs > 1 ? _oOp.vIn[1].ui64Offset : 0 );
				_wsOut.push_back( L']' );
				break;
			}
			case CLsCode::MX_LO_POPCOUNT : { fCall( Word( MX_W_POPCOUNT ), 0 ); break; }
			case CLsCode::MX_LO_LZCOUNT : { fCall( Word( MX_W_LZCOUNT ), 0 ); break; }
			case CLsCode::MX_LO_INTRINSIC : {
				std::wstring wsName = CLsCode::SharedIntrinsicName( _oOp.ui32Intrinsic );
				if ( wsName.empty() && _plLifter ) { wsName = _plLifter->IntrinsicName( _oOp.ui32Intrinsic ); }
				if ( wsName.empty() ) {
					wsName.push_back( L'#' );
					wsName += std::to_wstring( _oOp.ui32Intrinsic );
				}
				fCall( wsName, 0 );
				break;
			}
			case CLsCode::MX_LO_MULTIEQUAL : { fCall( Word( MX_W_PHI ), 0 ); break; }
			default : { _wsOut.push_back( L'?' ); }
		}
	}

	/**
	 * Writes a translation, one operation per line.
	 *
	 * \param _tTranslation The translation.
	 * \param _plLifter The lifter, or nullptr.
	 * \param _vLines Receives the lines.
	 **/
	void CLsPrinter::Translation( const CLsCode::MX_TRANSLATION &_tTranslation, const CLsLifter * _plLifter, std::vector<std::wstring> &_vLines ) {
		_vLines.clear();
		_vLines.reserve( _tTranslation.vOps.size() );
		for ( const auto & oOp : _tTranslation.vOps ) {
			std::wstring wsLine;
			Op( oOp, _plLifter, wsLine );
			_vLines.push_back( std::move( wsLine ) );
		}
	}

}	// namespace mx
