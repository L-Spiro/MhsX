#include "MXLsCodeValue.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>


namespace mx {

	namespace {

		/**
		 * Adds two values.
		 *
		 * \param _vA The first value.
		 * \param _vB The second value.
		 * \return Returns the sum (truncated to the full width).
		 **/
		CLsValue															Add( const CLsValue &_vA, const CLsValue &_vB ) {
			CLsValue vRet;
			uint64_t ui64Carry = 0;
			for ( uint32_t I = 0; I < CLsValue::MX_VS_LIMBS; ++I ) {
				const uint64_t ui64S = _vA.ui64Limbs[I] + _vB.ui64Limbs[I];
				const uint64_t ui64C1 = ui64S < _vA.ui64Limbs[I];
				vRet.ui64Limbs[I] = ui64S + ui64Carry;
				ui64Carry = ui64C1 | (vRet.ui64Limbs[I] < ui64S);
			}
			return vRet;
		}

		/**
		 * Negates a value (two's complement).
		 *
		 * \param _vA The value.
		 * \return Returns the negation.
		 **/
		CLsValue															Neg( const CLsValue &_vA ) {
			CLsValue vNot;
			for ( uint32_t I = 0; I < CLsValue::MX_VS_LIMBS; ++I ) { vNot.ui64Limbs[I] = ~_vA.ui64Limbs[I]; }
			return Add( vNot, CLsValue::FromU64( 1 ) );
		}

		/**
		 * Subtracts two values.
		 *
		 * \param _vA The first value.
		 * \param _vB The second value.
		 * \return Returns the difference (truncated to the full width).
		 **/
		CLsValue															Sub( const CLsValue &_vA, const CLsValue &_vB ) {
			return Add( _vA, Neg( _vB ) );
		}

		/**
		 * Multiplies two values.
		 *
		 * \param _vA The first value.
		 * \param _vB The second value.
		 * \return Returns the product (truncated to the full width).
		 **/
		CLsValue															Mul( const CLsValue &_vA, const CLsValue &_vB ) {
			uint32_t ui32Words[CLsValue::MX_VS_LIMBS*2*2] = {};
			uint32_t ui32A[CLsValue::MX_VS_LIMBS*2], ui32B[CLsValue::MX_VS_LIMBS*2];
			for ( uint32_t I = 0; I < CLsValue::MX_VS_LIMBS; ++I ) {
				ui32A[I*2] = uint32_t( _vA.ui64Limbs[I] );
				ui32A[I*2+1] = uint32_t( _vA.ui64Limbs[I] >> 32 );
				ui32B[I*2] = uint32_t( _vB.ui64Limbs[I] );
				ui32B[I*2+1] = uint32_t( _vB.ui64Limbs[I] >> 32 );
			}
			const uint32_t ui32N = CLsValue::MX_VS_LIMBS * 2;
			for ( uint32_t I = 0; I < ui32N; ++I ) {
				if ( !ui32A[I] ) { continue; }
				uint64_t ui64Carry = 0;
				for ( uint32_t J = 0; I + J < ui32N; ++J ) {
					const uint64_t ui64T = uint64_t( ui32A[I] ) * ui32B[J] + ui32Words[I+J] + ui64Carry;
					ui32Words[I+J] = uint32_t( ui64T );
					ui64Carry = ui64T >> 32;
				}
			}
			CLsValue vRet;
			for ( uint32_t I = 0; I < CLsValue::MX_VS_LIMBS; ++I ) { vRet.ui64Limbs[I] = uint64_t( ui32Words[I*2] ) | (uint64_t( ui32Words[I*2+1] ) << 32); }
			return vRet;
		}

		/**
		 * Shifts a value left.
		 *
		 * \param _vA The value.
		 * \param _ui32Bits The number of bits.
		 * \return Returns the shifted value.
		 **/
		CLsValue															Shl( const CLsValue &_vA, uint32_t _ui32Bits ) {
			CLsValue vRet;
			if ( _ui32Bits >= CLsValue::MX_VS_LIMBS * 64 ) { return vRet; }
			const uint32_t ui32Limbs = _ui32Bits / 64, ui32Shift = _ui32Bits % 64;
			for ( uint32_t I = CLsValue::MX_VS_LIMBS; I-- > ui32Limbs; ) {
				uint64_t ui64V = _vA.ui64Limbs[I-ui32Limbs] << ui32Shift;
				if ( ui32Shift && I > ui32Limbs ) { ui64V |= _vA.ui64Limbs[I-ui32Limbs-1] >> (64 - ui32Shift); }
				vRet.ui64Limbs[I] = ui64V;
			}
			return vRet;
		}

		/**
		 * Shifts a value right (unsigned).
		 *
		 * \param _vA The value.
		 * \param _ui32Bits The number of bits.
		 * \return Returns the shifted value.
		 **/
		CLsValue															Shr( const CLsValue &_vA, uint32_t _ui32Bits ) {
			CLsValue vRet;
			if ( _ui32Bits >= CLsValue::MX_VS_LIMBS * 64 ) { return vRet; }
			const uint32_t ui32Limbs = _ui32Bits / 64, ui32Shift = _ui32Bits % 64;
			for ( uint32_t I = 0; I + ui32Limbs < CLsValue::MX_VS_LIMBS; ++I ) {
				uint64_t ui64V = _vA.ui64Limbs[I+ui32Limbs] >> ui32Shift;
				if ( ui32Shift && I + ui32Limbs + 1 < CLsValue::MX_VS_LIMBS ) { ui64V |= _vA.ui64Limbs[I+ui32Limbs+1] << (64 - ui32Shift); }
				vRet.ui64Limbs[I] = ui64V;
			}
			return vRet;
		}

		/**
		 * Compares two values (unsigned, full width).
		 *
		 * \param _vA The first value.
		 * \param _vB The second value.
		 * \return Returns -1, 0, or 1.
		 **/
		int																	Compare( const CLsValue &_vA, const CLsValue &_vB ) {
			for ( uint32_t I = CLsValue::MX_VS_LIMBS; I--; ) {
				if ( _vA.ui64Limbs[I] != _vB.ui64Limbs[I] ) { return _vA.ui64Limbs[I] < _vB.ui64Limbs[I] ? -1 : 1; }
			}
			return 0;
		}

		/**
		 * Divides two unsigned values.
		 *
		 * \param _vA The dividend.
		 * \param _vB The divisor (not 0).
		 * \param _ui32Size The size of the values, in bytes.
		 * \param _vQ Receives the quotient.
		 * \param _vR Receives the remainder.
		 **/
		void																DivMod( const CLsValue &_vA, const CLsValue &_vB, uint32_t _ui32Size, CLsValue &_vQ, CLsValue &_vR ) {
			_vQ = CLsValue();
			_vR = CLsValue();
			if ( _ui32Size <= 8 ) {
				_vQ.ui64Limbs[0] = _vA.ui64Limbs[0] / _vB.ui64Limbs[0];
				_vR.ui64Limbs[0] = _vA.ui64Limbs[0] % _vB.ui64Limbs[0];
				return;
			}
			for ( uint32_t I = _ui32Size * 8; I--; ) {
				_vR = Shl( _vR, 1 );
				_vR.ui64Limbs[0] |= (_vA.ui64Limbs[I/64] >> (I % 64)) & 1;
				if ( Compare( _vR, _vB ) >= 0 ) {
					_vR = Sub( _vR, _vB );
					_vQ.ui64Limbs[I/64] |= 1ULL << (I % 64);
				}
			}
		}

		/**
		 * Reads a floating-point value.
		 *
		 * \param _vV The bits.
		 * \param _ui32Size The size (4 or 8).
		 * \return Returns the value as a double.
		 **/
		double																ToFloat( const CLsValue &_vV, uint32_t _ui32Size ) {
			if ( _ui32Size == 4 ) {
				float fV;
				const uint32_t ui32Bits = uint32_t( _vV.ui64Limbs[0] );
				std::memcpy( &fV, &ui32Bits, 4 );
				return double( fV );
			}
			double dV;
			std::memcpy( &dV, &_vV.ui64Limbs[0], 8 );
			return dV;
		}

		/**
		 * Makes the bits of a floating-point value.
		 *
		 * \param _dV The value.
		 * \param _ui32Size The size (4 or 8).
		 * \return Returns the bits.
		 **/
		CLsValue															FromFloat( double _dV, uint32_t _ui32Size ) {
			CLsValue vRet;
			if ( _ui32Size == 4 ) {
				const float fV = float( _dV );
				uint32_t ui32Bits;
				std::memcpy( &ui32Bits, &fV, 4 );
				vRet.ui64Limbs[0] = ui32Bits;
			}
			else { std::memcpy( &vRet.ui64Limbs[0], &_dV, 8 ); }
			return vRet;
		}

		/**
		 * Applies a floating-point operation with float precision when the size is 4.
		 *
		 * \param _ui8Opcode The operation.
		 * \param _dA The first input.
		 * \param _dB The second input.
		 * \param _ui32Size The size (4 or 8).
		 * \return Returns the result.
		 **/
		double																FloatArith( uint8_t _ui8Opcode, double _dA, double _dB, uint32_t _ui32Size ) {
			if ( _ui32Size == 4 ) {
				const float fA = float( _dA ), fB = float( _dB );
				switch ( _ui8Opcode ) {
					case CLsCode::MX_LO_FLOAT_ADD : { return double( fA + fB ); }
					case CLsCode::MX_LO_FLOAT_SUB : { return double( fA - fB ); }
					case CLsCode::MX_LO_FLOAT_MULT : { return double( fA * fB ); }
					case CLsCode::MX_LO_FLOAT_DIV : { return double( fA / fB ); }
					default : { return double( std::sqrt( fA ) ); }
				}
			}
			switch ( _ui8Opcode ) {
				case CLsCode::MX_LO_FLOAT_ADD : { return _dA + _dB; }
				case CLsCode::MX_LO_FLOAT_SUB : { return _dA - _dB; }
				case CLsCode::MX_LO_FLOAT_MULT : { return _dA * _dB; }
				case CLsCode::MX_LO_FLOAT_DIV : { return _dA / _dB; }
				default : { return std::sqrt( _dA ); }
			}
		}

	}	// namespace


	/**
	 * Makes a value from a 64-bit number.
	 *
	 * \param _ui64Value The number.
	 * \return Returns the value.
	 **/
	CLsValue CLsValue::FromU64( uint64_t _ui64Value ) {
		CLsValue vRet;
		vRet.ui64Limbs[0] = _ui64Value;
		return vRet;
	}

	/**
	 * Makes a value from little-endian bytes.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes (at most CLsCode::MX_LS_MAX_BYTES are used).
	 * \return Returns the value.
	 **/
	CLsValue CLsValue::FromBytes( const uint8_t * _pui8Bytes, size_t _sSize ) {
		CLsValue vRet;
		for ( size_t I = 0; I < _sSize && I < CLsCode::MX_LS_MAX_BYTES; ++I ) { vRet.ui64Limbs[I/8] |= uint64_t( _pui8Bytes[I] ) << ((I % 8) * 8); }
		return vRet;
	}

	/**
	 * Writes the value as little-endian bytes.
	 *
	 * \param _pui8Bytes Receives the bytes.
	 * \param _sSize The number of bytes.
	 **/
	void CLsValue::ToBytes( uint8_t * _pui8Bytes, size_t _sSize ) const {
		for ( size_t I = 0; I < _sSize; ++I ) { _pui8Bytes[I] = I < CLsCode::MX_LS_MAX_BYTES ? uint8_t( ui64Limbs[I/8] >> ((I % 8) * 8) ) : 0; }
	}

	/**
	 * Clears the bits above a size.
	 *
	 * \param _ui32Size The size, in bytes.
	 **/
	void CLsValue::Mask( uint32_t _ui32Size ) {
		for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) {
			const uint32_t ui32Start = I * 8;
			if ( ui32Start >= _ui32Size ) { ui64Limbs[I] = 0; }
			else if ( _ui32Size - ui32Start < 8 ) { ui64Limbs[I] &= (1ULL << ((_ui32Size - ui32Start) * 8)) - 1; }
		}
	}

	/**
	 * Determines whether the value is 0.
	 *
	 * \return Returns true if every bit is 0.
	 **/
	bool CLsValue::IsZero() const {
		for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) {
			if ( ui64Limbs[I] ) { return false; }
		}
		return true;
	}

	/**
	 * Gets the sign bit at a size.
	 *
	 * \param _ui32Size The size, in bytes.
	 * \return Returns true if the top bit of the size is set.
	 **/
	bool CLsValue::Sign( uint32_t _ui32Size ) const {
		if ( !_ui32Size || _ui32Size > CLsCode::MX_LS_MAX_BYTES ) { return false; }
		const uint32_t ui32Bit = _ui32Size * 8 - 1;
		return ((ui64Limbs[ui32Bit/64] >> (ui32Bit % 64)) & 1) != 0;
	}

	/**
	 * Sign-extends the value from a size to the full width.
	 *
	 * \param _ui32Size The size, in bytes.
	 **/
	void CLsValue::SignExtend( uint32_t _ui32Size ) {
		if ( !_ui32Size || _ui32Size >= CLsCode::MX_LS_MAX_BYTES ) { return; }
		const bool bNeg = Sign( _ui32Size );
		Mask( _ui32Size );
		if ( !bNeg ) { return; }
		for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) {
			const uint32_t ui32Start = I * 8;
			if ( ui32Start >= _ui32Size ) { ui64Limbs[I] = ~0ULL; }
			else if ( _ui32Size - ui32Start < 8 ) { ui64Limbs[I] |= ~((1ULL << ((_ui32Size - ui32Start) * 8)) - 1); }
		}
	}

	/**
	 * Evaluates an operation that is not a load, store, branch, call, return, or intrinsic.
	 *
	 * \param _ui8Opcode The CLsCode::MX_OPCODES value.
	 * \param _pvIn The inputs.
	 * \param _pui32Sizes The sizes of the inputs, in bytes.
	 * \param _sInputs The number of inputs.
	 * \param _ui32OutSize The size of the output, in bytes.
	 * \param _vOut Receives the output.
	 * \return Returns false if the operation cannot be evaluated (division by 0, an unsupported floating-point size, or a bad operation).
	 **/
	bool CLsValue::Evaluate( uint8_t _ui8Opcode, const CLsValue * _pvIn, const uint32_t * _pui32Sizes, size_t _sInputs, uint32_t _ui32OutSize, CLsValue &_vOut ) {
		if ( !_ui32OutSize || _ui32OutSize > CLsCode::MX_LS_MAX_BYTES ) { return false; }
		if ( _sInputs < CLsCode::InputCount( _ui8Opcode ) ) { return false; }
		CLsValue vA, vB;
		uint32_t ui32SizeA = 0, ui32SizeB = 0;
		if ( _sInputs > 0 ) {
			vA = _pvIn[0];
			ui32SizeA = std::min<uint32_t>( _pui32Sizes[0], CLsCode::MX_LS_MAX_BYTES );
			vA.Mask( ui32SizeA );
		}
		if ( _sInputs > 1 ) {
			vB = _pvIn[1];
			ui32SizeB = std::min<uint32_t>( _pui32Sizes[1], CLsCode::MX_LS_MAX_BYTES );
			vB.Mask( ui32SizeB );
		}
		auto fBool = [&]( bool _bV ) {
			_vOut = FromU64( _bV ? 1 : 0 );
			_vOut.Mask( _ui32OutSize );
			return true;
		};
		auto fSigned = [&]( CLsValue _vV, uint32_t _ui32Size ) {
			_vV.SignExtend( _ui32Size );
			return _vV;
		};
		auto fScompare = [&]() {
			const bool bSa = vA.Sign( ui32SizeA ), bSb = vB.Sign( ui32SizeA );
			if ( bSa != bSb ) { return bSa ? -1 : 1; }
			return Compare( vA, vB );
		};
		auto fCount = [&]() -> uint32_t {
			for ( uint32_t I = 1; I < MX_VS_LIMBS; ++I ) {
				if ( vB.ui64Limbs[I] ) { return 0xFFFFFFFFU; }
			}
			return vB.ui64Limbs[0] > 0xFFFFFFFFULL ? 0xFFFFFFFFU : uint32_t( vB.ui64Limbs[0] );
		};
		_vOut = CLsValue();
		switch ( _ui8Opcode ) {
			case CLsCode::MX_LO_COPY : { _vOut = vA; break; }
			case CLsCode::MX_LO_INT_EQUAL : { return fBool( Compare( vA, vB ) == 0 ); }
			case CLsCode::MX_LO_INT_NOTEQUAL : { return fBool( Compare( vA, vB ) != 0 ); }
			case CLsCode::MX_LO_INT_LESS : { return fBool( Compare( vA, vB ) < 0 ); }
			case CLsCode::MX_LO_INT_LESSEQUAL : { return fBool( Compare( vA, vB ) <= 0 ); }
			case CLsCode::MX_LO_INT_SLESS : { return fBool( fScompare() < 0 ); }
			case CLsCode::MX_LO_INT_SLESSEQUAL : { return fBool( fScompare() <= 0 ); }
			case CLsCode::MX_LO_INT_ZEXT : { _vOut = vA; break; }
			case CLsCode::MX_LO_INT_SEXT : { _vOut = fSigned( vA, ui32SizeA ); break; }
			case CLsCode::MX_LO_INT_ADD : { _vOut = Add( vA, vB ); break; }
			case CLsCode::MX_LO_INT_SUB : { _vOut = Sub( vA, vB ); break; }
			case CLsCode::MX_LO_INT_CARRY : {
				CLsValue vS = Add( vA, vB );
				vS.Mask( ui32SizeA );
				return fBool( Compare( vS, vA ) < 0 );
			}
			case CLsCode::MX_LO_INT_SCARRY : {
				CLsValue vS = Add( vA, vB );
				const bool bSa = vA.Sign( ui32SizeA ), bSb = vB.Sign( ui32SizeA ), bSs = vS.Sign( ui32SizeA );
				return fBool( bSa == bSb && bSs != bSa );
			}
			case CLsCode::MX_LO_INT_SBORROW : {
				CLsValue vS = Sub( vA, vB );
				const bool bSa = vA.Sign( ui32SizeA ), bSb = vB.Sign( ui32SizeA ), bSs = vS.Sign( ui32SizeA );
				return fBool( bSa != bSb && bSs != bSa );
			}
			case CLsCode::MX_LO_INT_NEG : { _vOut = Neg( vA ); break; }
			case CLsCode::MX_LO_INT_NOT : {
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] = ~vA.ui64Limbs[I]; }
				break;
			}
			case CLsCode::MX_LO_INT_XOR : {
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] = vA.ui64Limbs[I] ^ vB.ui64Limbs[I]; }
				break;
			}
			case CLsCode::MX_LO_INT_AND : {
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] = vA.ui64Limbs[I] & vB.ui64Limbs[I]; }
				break;
			}
			case CLsCode::MX_LO_INT_OR : {
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] = vA.ui64Limbs[I] | vB.ui64Limbs[I]; }
				break;
			}
			case CLsCode::MX_LO_INT_LEFT : {
				const uint32_t ui32C = fCount();
				_vOut = ui32C >= ui32SizeA * 8 ? CLsValue() : Shl( vA, ui32C );
				break;
			}
			case CLsCode::MX_LO_INT_RIGHT : {
				const uint32_t ui32C = fCount();
				_vOut = ui32C >= ui32SizeA * 8 ? CLsValue() : Shr( vA, ui32C );
				break;
			}
			case CLsCode::MX_LO_INT_SRIGHT : {
				const uint32_t ui32C = fCount();
				const bool bNeg = vA.Sign( ui32SizeA );
				CLsValue vS = fSigned( vA, ui32SizeA );
				if ( ui32C >= ui32SizeA * 8 ) {
					for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] = bNeg ? ~0ULL : 0; }
				}
				else {
					_vOut = Shr( vS, ui32C );
					if ( bNeg && ui32C ) {
						CLsValue vFill;
						for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { vFill.ui64Limbs[I] = ~0ULL; }
						vFill = Shl( vFill, MX_VS_LIMBS * 64 - ui32C );
						for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] |= vFill.ui64Limbs[I]; }
					}
				}
				break;
			}
			case CLsCode::MX_LO_INT_MULT : { _vOut = Mul( vA, vB ); break; }
			case CLsCode::MX_LO_INT_DIV : {}
			case CLsCode::MX_LO_INT_REM : {
				if ( vB.IsZero() ) { return false; }
				CLsValue vQ, vR;
				DivMod( vA, vB, std::max( ui32SizeA, ui32SizeB ), vQ, vR );
				_vOut = _ui8Opcode == CLsCode::MX_LO_INT_DIV ? vQ : vR;
				break;
			}
			case CLsCode::MX_LO_INT_SDIV : {}
			case CLsCode::MX_LO_INT_SREM : {
				if ( vB.IsZero() ) { return false; }
				const bool bNa = vA.Sign( ui32SizeA ), bNb = vB.Sign( ui32SizeA );
				CLsValue vAa = bNa ? Neg( fSigned( vA, ui32SizeA ) ) : vA, vAb = bNb ? Neg( fSigned( vB, ui32SizeA ) ) : vB;
				vAa.Mask( ui32SizeA );
				vAb.Mask( ui32SizeA );
				CLsValue vQ, vR;
				DivMod( vAa, vAb, ui32SizeA, vQ, vR );
				if ( _ui8Opcode == CLsCode::MX_LO_INT_SDIV ) { _vOut = (bNa != bNb) ? Neg( vQ ) : vQ; }
				else { _vOut = bNa ? Neg( vR ) : vR; }
				break;
			}
			case CLsCode::MX_LO_BOOL_NOT : { return fBool( vA.IsZero() ); }
			case CLsCode::MX_LO_BOOL_XOR : { return fBool( vA.IsZero() != vB.IsZero() ); }
			case CLsCode::MX_LO_BOOL_AND : { return fBool( !vA.IsZero() && !vB.IsZero() ); }
			case CLsCode::MX_LO_BOOL_OR : { return fBool( !vA.IsZero() || !vB.IsZero() ); }
			case CLsCode::MX_LO_PIECE : {
				_vOut = Shl( vA, ui32SizeB * 8 );
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) { _vOut.ui64Limbs[I] |= vB.ui64Limbs[I]; }
				break;
			}
			case CLsCode::MX_LO_SUBPIECE : {
				const uint32_t ui32C = fCount();
				_vOut = ui32C >= CLsCode::MX_LS_MAX_BYTES ? CLsValue() : Shr( vA, ui32C * 8 );
				break;
			}
			case CLsCode::MX_LO_POPCOUNT : {
				uint64_t ui64N = 0;
				for ( uint32_t I = 0; I < MX_VS_LIMBS; ++I ) {
					for ( uint64_t ui64V = vA.ui64Limbs[I]; ui64V; ui64V &= ui64V - 1 ) { ++ui64N; }
				}
				_vOut = FromU64( ui64N );
				break;
			}
			case CLsCode::MX_LO_LZCOUNT : {
				uint64_t ui64N = 0;
				for ( uint32_t I = ui32SizeA * 8; I--; ) {
					if ( (vA.ui64Limbs[I/64] >> (I % 64)) & 1 ) { break; }
					++ui64N;
				}
				_vOut = FromU64( ui64N );
				break;
			}
			default : {
				if ( _ui8Opcode < CLsCode::MX_LO_FLOAT_EQUAL || _ui8Opcode > CLsCode::MX_LO_FLOAT_ROUND ) { return false; }
				const bool bInt = _ui8Opcode == CLsCode::MX_LO_FLOAT_INT2FLOAT;
				if ( !bInt && ui32SizeA != 4 && ui32SizeA != 8 ) { return false; }
				const double dA = bInt ? 0.0 : ToFloat( vA, ui32SizeA );
				const double dB = (_sInputs > 1 && (ui32SizeB == 4 || ui32SizeB == 8)) ? ToFloat( vB, ui32SizeB ) : 0.0;
				switch ( _ui8Opcode ) {
					case CLsCode::MX_LO_FLOAT_EQUAL : { return fBool( dA == dB ); }
					case CLsCode::MX_LO_FLOAT_NOTEQUAL : { return fBool( dA != dB ); }
					case CLsCode::MX_LO_FLOAT_LESS : { return fBool( dA < dB ); }
					case CLsCode::MX_LO_FLOAT_LESSEQUAL : { return fBool( dA <= dB ); }
					case CLsCode::MX_LO_FLOAT_NAN : { return fBool( std::isnan( dA ) ); }
					case CLsCode::MX_LO_FLOAT_ADD : {}
					case CLsCode::MX_LO_FLOAT_SUB : {}
					case CLsCode::MX_LO_FLOAT_MULT : {}
					case CLsCode::MX_LO_FLOAT_DIV : {}
					case CLsCode::MX_LO_FLOAT_SQRT : {
						if ( _ui32OutSize != ui32SizeA ) { return false; }
						_vOut = FromFloat( FloatArith( _ui8Opcode, dA, dB, ui32SizeA ), ui32SizeA );
						break;
					}
					case CLsCode::MX_LO_FLOAT_NEG : {}
					case CLsCode::MX_LO_FLOAT_ABS : {
						_vOut = vA;
						const uint32_t ui32Bit = ui32SizeA * 8 - 1;
						if ( _ui8Opcode == CLsCode::MX_LO_FLOAT_NEG ) { _vOut.ui64Limbs[0] ^= 1ULL << ui32Bit; }
						else { _vOut.ui64Limbs[0] &= ~(1ULL << ui32Bit); }
						break;
					}
					case CLsCode::MX_LO_FLOAT_INT2FLOAT : {
						if ( _ui32OutSize != 4 && _ui32OutSize != 8 ) { return false; }
						const CLsValue vS = fSigned( vA, ui32SizeA );
						const int64_t i64V = int64_t( vS.ui64Limbs[0] );
						_vOut = _ui32OutSize == 4 ? FromFloat( double( float( i64V ) ), 4 ) : FromFloat( double( i64V ), 8 );
						break;
					}
					case CLsCode::MX_LO_FLOAT_FLOAT2FLOAT : {
						if ( _ui32OutSize != 4 && _ui32OutSize != 8 ) { return false; }
						_vOut = FromFloat( dA, _ui32OutSize );
						break;
					}
					case CLsCode::MX_LO_FLOAT_TRUNC : {
						if ( _ui32OutSize > 8 ) { return false; }
						const double dLimit = std::ldexp( 1.0, int( _ui32OutSize * 8 - 1 ) );
						const double dT = std::trunc( dA );
						if ( std::isnan( dT ) || dT >= dLimit || dT < -dLimit ) { _vOut = FromU64( 1ULL << (_ui32OutSize * 8 - 1) ); }
						else { _vOut = FromU64( uint64_t( int64_t( dT ) ) ); }
						break;
					}
					case CLsCode::MX_LO_FLOAT_CEIL : { _vOut = FromFloat( std::ceil( dA ), ui32SizeA ); break; }
					case CLsCode::MX_LO_FLOAT_FLOOR : { _vOut = FromFloat( std::floor( dA ), ui32SizeA ); break; }
					case CLsCode::MX_LO_FLOAT_ROUND : { _vOut = FromFloat( std::nearbyint( dA ), ui32SizeA ); break; }
					default : { return false; }
				}
			}
		}
		_vOut.Mask( _ui32OutSize );
		return true;
	}

}	// namespace mx
