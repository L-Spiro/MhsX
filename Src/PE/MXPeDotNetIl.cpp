#include "MXPeDotNet.h"

#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeDotNet												C;

		const uint8_t g_ui8Ops1[0xE1] = {
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_VAR1, C::MX_O_VAR1,
			C::MX_O_VAR1, C::MX_O_VAR1, C::MX_O_VAR1, C::MX_O_VAR1, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_I1,
			C::MX_O_I4, C::MX_O_I8, C::MX_O_R4, C::MX_O_R8, C::MX_O_INVALID, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_METHOD,
			C::MX_O_METHOD, C::MX_O_SIG, C::MX_O_NONE, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1,
			C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1, C::MX_O_BR1,
			C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4,
			C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_BR4, C::MX_O_SWITCH, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_METHOD,
			C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_STRING, C::MX_O_METHOD, C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_INVALID,
			C::MX_O_INVALID, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_FIELD, C::MX_O_FIELD, C::MX_O_FIELD, C::MX_O_FIELD, C::MX_O_FIELD,
			C::MX_O_FIELD, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_TYPE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_INVALID, C::MX_O_INVALID,
			C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID,
			C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID,
			C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_TYPE, C::MX_O_INVALID,
			C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID, C::MX_O_INVALID,
			C::MX_O_TOKEN, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_BR4, C::MX_O_BR1, C::MX_O_NONE,
			C::MX_O_NONE,
		};
		const uint8_t g_ui8Ops2[0x1F] = {
			C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_METHOD, C::MX_O_METHOD,
			C::MX_O_INVALID, C::MX_O_VAR2, C::MX_O_VAR2, C::MX_O_VAR2, C::MX_O_VAR2, C::MX_O_VAR2, C::MX_O_VAR2, C::MX_O_NONE,
			C::MX_O_INVALID, C::MX_O_NONE, C::MX_O_U1, C::MX_O_NONE, C::MX_O_NONE, C::MX_O_TYPE, C::MX_O_TYPE, C::MX_O_NONE,
			C::MX_O_NONE, C::MX_O_U1, C::MX_O_NONE, C::MX_O_INVALID, C::MX_O_TYPE, C::MX_O_NONE, C::MX_O_NONE,
		};

		constexpr uint32_t												MAX_CODE = 16 * 1024 * 1024;

		uint16_t														Le16( const uint8_t * _pui8P ) { return uint16_t( _pui8P[0] | (_pui8P[1] << 8) ); }

		uint32_t														Le32( const uint8_t * _pui8P ) { return uint32_t( _pui8P[0] ) | (uint32_t( _pui8P[1] ) << 8) | (uint32_t( _pui8P[2] ) << 16) | (uint32_t( _pui8P[3] ) << 24); }

		std::wstring													Label( uint64_t _ui64Offset ) {
			std::wstring wsRet = C::Hex( _ui64Offset, 4 );
			return _DEC_WS_27122331_IL_ + wsRet.substr( 2 );
		}

		std::wstring													Narrow( const char * _pcText ) {
			std::wstring wsRet;
			for ( ; _pcText && (*_pcText); ++_pcText ) { wsRet.push_back( wchar_t( uint8_t( (*_pcText) ) ) ); }
			return wsRet;
		}

	}	// namespace

	// == Functions.
	/**
	 * Reads the IL body of a method.
	 *
	 * \param _ui32Method The MethodDef row.
	 * \param _mbBody Receives the body.
	 * \return Returns true if the body was read.
	 **/
	bool CPeDotNet::ReadMethodBody( uint32_t _ui32Method, MX_METHOD_BODY &_mbBody ) const {
		_mbBody = MX_METHOD_BODY();
		if ( !m_ppoPe || !_ui32Method || _ui32Method > Rows( MX_T_METHODDEF ) ) {
			_mbBody.wsError = _DEC_WS_2C0AE645_The_method_does_not_exist_;
			return false;
		}
		const uint32_t ui32Rva = Value( MX_T_METHODDEF, _ui32Method, 0 );
		const uint16_t ui16Impl = uint16_t( Value( MX_T_METHODDEF, _ui32Method, 1 ) );
		const uint16_t ui16Flags = uint16_t( Value( MX_T_METHODDEF, _ui32Method, 2 ) );
		if ( !ui32Rva ) {
			if ( ui16Flags & 0x400 ) { _mbBody.wsError = _DEC_WS_CEB038D0_The_method_is_abstract_and_has_no_body_; }
			else if ( ui16Flags & 0x2000 ) { _mbBody.wsError = _DEC_WS_C407F1D8_The_method_is_a_P_Invoke_stub__its_code_is_in_a_native_library_; }
			else if ( ui16Impl & 0x1000 ) { _mbBody.wsError = _DEC_WS_89E66F3F_The_method_is_implemented_inside_the_runtime__internalcall__; }
			else if ( (ui16Impl & 3) == 3 ) { _mbBody.wsError = _DEC_WS_A4CF27A9_The_method_is_implemented_by_the_runtime__for_example_a_delegate_method__; }
			else { _mbBody.wsError = _DEC_WS_7FD2B126_The_method_has_no_body__RVA_0__; }
			return false;
		}
		if ( (ui16Impl & 3) == 1 ) {
			_mbBody.wsError = _DEC_WS_E8D33234_The_method_is_native_code_at_RVA_ + Hex( ui32Rva, 8 ) + _DEC_WS_A26E1D08___use_the_Disassembly_page_to_view_it_;
			return false;
		}
		uint64_t ui64Off = 0;
		if ( !m_ppoPe->RvaToFileOffset( ui32Rva, ui64Off ) || ui64Off >= m_ppoPe->FileSize() ) {
			_mbBody.wsError = _DEC_WS_2BE12E7E_The_method_body_lies_outside_the_file_;
			return false;
		}
		_mbBody.ui64FileOffset = ui64Off;
		uint8_t ui8Hdr[12] = {};
		const uint32_t ui32HdrRead = uint32_t( std::min<uint64_t>( 12, m_ppoPe->FileSize() - ui64Off ) );
		if ( !m_ppoPe->ReadFileBytes( ui64Off, ui8Hdr, ui32HdrRead ) ) {
			_mbBody.wsError = _DEC_WS_BB9B35EF_The_method_header_could_not_be_read_;
			return false;
		}
		uint16_t ui16FatFlags = 0;
		if ( (ui8Hdr[0] & 3) == 2 ) {
			_mbBody.bTiny = true;
			_mbBody.ui32HeaderSize = 1;
			_mbBody.ui32CodeSize = ui8Hdr[0] >> 2;
		}
		else if ( (ui8Hdr[0] & 3) == 3 && ui32HdrRead >= 12 ) {
			ui16FatFlags = uint16_t( Le16( ui8Hdr ) & 0x0FFF );
			_mbBody.ui32HeaderSize = uint32_t( Le16( ui8Hdr ) >> 12 ) * 4;
			_mbBody.ui16MaxStack = Le16( ui8Hdr + 2 );
			_mbBody.ui32CodeSize = Le32( ui8Hdr + 4 );
			_mbBody.ui32LocalSig = Le32( ui8Hdr + 8 );
			_mbBody.bInitLocals = (ui16FatFlags & 0x10) != 0;
			if ( _mbBody.ui32HeaderSize < 12 ) {
				_mbBody.wsError = _DEC_WS_C7BF25C1_The_fat_method_header_declares_a_size_of_ + std::to_wstring( _mbBody.ui32HeaderSize ) + _DEC_WS_91AAD3F7__bytes_;
				return false;
			}
		}
		else {
			_mbBody.wsError = _DEC_WS_8BFB4F06_The_method_header_is_not_a_valid_tiny_or_fat_header_;
			return false;
		}
		if ( _mbBody.ui32CodeSize > MAX_CODE || ui64Off + _mbBody.ui32HeaderSize + _mbBody.ui32CodeSize > m_ppoPe->FileSize() ) {
			_mbBody.wsError = _DEC_WS_A71ACBD9_The_IL_runs_past_the_end_of_the_file_;
			return false;
		}
		try {
			_mbBody.vCode.resize( _mbBody.ui32CodeSize );
		}
		catch ( ... ) {
			_mbBody.wsError = _DEC_WS_1D798894_There_is_not_enough_memory_to_read_the_IL_;
			return false;
		}
		if ( _mbBody.ui32CodeSize && !m_ppoPe->ReadFileBytes( ui64Off + _mbBody.ui32HeaderSize, _mbBody.vCode.data(), _mbBody.ui32CodeSize ) ) {
			_mbBody.wsError = _DEC_WS_75CA9596_The_IL_could_not_be_read_;
			return false;
		}
		_mbBody.ui32TotalSize = _mbBody.ui32HeaderSize + _mbBody.ui32CodeSize;
		if ( ui16FatFlags & 0x08 ) {
			uint64_t ui64Sect = (uint64_t( ui32Rva ) + _mbBody.ui32HeaderSize + _mbBody.ui32CodeSize + 3) & ~uint64_t( 3 );
			bool bMore = true;
			for ( uint32_t S = 0; S < 16 && bMore && ui64Sect <= 0xFFFFFFFF; ++S ) {
				uint8_t ui8SH[4] = {};
				if ( !ReadRva( uint32_t( ui64Sect ), ui8SH, 4 ) ) {
					_mbBody.wsError = _DEC_WS_D200940E_An_extra_data_section_of_the_method_lies_outside_the_file_;
					break;
				}
				const uint8_t ui8Kind = ui8SH[0];
				const bool bFat = (ui8Kind & 0x40) != 0;
				bMore = (ui8Kind & 0x80) != 0;
				const uint32_t ui32Size = bFat ? (uint32_t( ui8SH[1] ) | (uint32_t( ui8SH[2] ) << 8) | (uint32_t( ui8SH[3] ) << 16)) : ui8SH[1];
				if ( ui32Size < 4 ) { break; }
				if ( (ui8Kind & 0x3F) == 0x01 ) {
					const uint32_t ui32Each = bFat ? 24 : 12;
					const uint32_t ui32N = std::min<uint32_t>( (ui32Size - 4) / ui32Each, 65536 );
					std::vector<uint8_t> vClauses( size_t( ui32N ) * ui32Each );
					if ( ui32N && !ReadRva( uint32_t( ui64Sect + 4 ), vClauses.data(), uint32_t( vClauses.size() ) ) ) {
						_mbBody.wsError = _DEC_WS_32E7BA6A_The_exception_clauses_could_not_be_read_;
						break;
					}
					for ( uint32_t I = 0; I < ui32N; ++I ) {
						const uint8_t * pui8C = vClauses.data() + size_t( I ) * ui32Each;
						MX_EH_CLAUSE ecClause;
						if ( bFat ) {
							ecClause.ui32Flags = Le32( pui8C );
							ecClause.ui32TryOffset = Le32( pui8C + 4 );
							ecClause.ui32TryLength = Le32( pui8C + 8 );
							ecClause.ui32HandlerOffset = Le32( pui8C + 12 );
							ecClause.ui32HandlerLength = Le32( pui8C + 16 );
							ecClause.ui32Extra = Le32( pui8C + 20 );
						}
						else {
							ecClause.ui32Flags = Le16( pui8C );
							ecClause.ui32TryOffset = Le16( pui8C + 2 );
							ecClause.ui32TryLength = pui8C[4];
							ecClause.ui32HandlerOffset = Le16( pui8C + 5 );
							ecClause.ui32HandlerLength = pui8C[7];
							ecClause.ui32Extra = Le32( pui8C + 8 );
						}
						_mbBody.vClauses.push_back( ecClause );
					}
				}
				_mbBody.ui32TotalSize = uint32_t( std::min<uint64_t>( ui64Sect + ui32Size - ui32Rva, 0xFFFFFFFF ) );
				ui64Sect = (ui64Sect + ui32Size + 3) & ~uint64_t( 3 );
			}
		}
		_mbBody.bValid = true;
		return true;
	}

	/**
	 * Decodes IL.
	 *
	 * \param _mbBody The body.
	 * \param _cContext The generic context.
	 * \return Returns the instructions.
	 **/
	std::vector<CPeDotNet::MX_INSTRUCTION> CPeDotNet::Disassemble( const MX_METHOD_BODY &_mbBody, const MX_CONTEXT &_cContext ) const {
		std::vector<MX_INSTRUCTION> vRet;
		const uint8_t * pui8C = _mbBody.vCode.data();
		const size_t sSize = _mbBody.vCode.size();
		size_t sPos = 0;
		while ( sPos < sSize ) {
			MX_INSTRUCTION iIns;
			iIns.ui32Offset = uint32_t( sPos );
			uint16_t ui16Op = pui8C[sPos++];
			if ( ui16Op == 0xFE ) {
				if ( sPos >= sSize ) {
					iIns.ui16Opcode = 0xFE;
					iIns.ui8Operand = MX_O_INVALID;
					iIns.ui32Size = 1;
					iIns.ui8Size = 1;
					vRet.push_back( iIns );
					break;
				}
				ui16Op = uint16_t( 0xFE00 | pui8C[sPos++] );
			}
			iIns.ui16Opcode = ui16Op;
			iIns.ui8Operand = OpcodeOperand( ui16Op );
			auto fNeed = [&]( size_t _sN ) { return sPos + _sN <= sSize; };
			bool bOk = true;
			char szBuf[64];
			switch ( iIns.ui8Operand ) {
				case MX_O_NONE : { break; }
				case MX_O_I1 : {
					if ( !(bOk = fNeed( 1 )) ) { break; }
					iIns.ui64Operand = uint64_t( int64_t( int8_t( pui8C[sPos] ) ) );
					iIns.wsOperand = std::to_wstring( int8_t( pui8C[sPos] ) );
					sPos += 1;
					break;
				}
				case MX_O_U1 : {}
				case MX_O_VAR1 : {
					if ( !(bOk = fNeed( 1 )) ) { break; }
					iIns.ui64Operand = pui8C[sPos];
					iIns.wsOperand = std::to_wstring( pui8C[sPos] );
					sPos += 1;
					break;
				}
				case MX_O_VAR2 : {
					if ( !(bOk = fNeed( 2 )) ) { break; }
					iIns.ui64Operand = Le16( pui8C + sPos );
					iIns.wsOperand = std::to_wstring( Le16( pui8C + sPos ) );
					sPos += 2;
					break;
				}
				case MX_O_I4 : {
					if ( !(bOk = fNeed( 4 )) ) { break; }
					iIns.ui64Operand = uint64_t( int64_t( int32_t( Le32( pui8C + sPos ) ) ) );
					iIns.wsOperand = std::to_wstring( int32_t( Le32( pui8C + sPos ) ) );
					sPos += 4;
					break;
				}
				case MX_O_I8 : {
					if ( !(bOk = fNeed( 8 )) ) { break; }
					std::memcpy( &iIns.ui64Operand, pui8C + sPos, 8 );
					iIns.wsOperand = std::to_wstring( int64_t( iIns.ui64Operand ) );
					sPos += 8;
					break;
				}
				case MX_O_R4 : {
					if ( !(bOk = fNeed( 4 )) ) { break; }
					float fV = 0.0f;
					std::memcpy( &fV, pui8C + sPos, 4 );
					iIns.ui64Operand = Le32( pui8C + sPos );
					std::snprintf( szBuf, sizeof( szBuf ), _DEC_S_592992BB___9g.c_str(), double( fV ) );
					iIns.wsOperand = Narrow( szBuf );
					sPos += 4;
					break;
				}
				case MX_O_R8 : {
					if ( !(bOk = fNeed( 8 )) ) { break; }
					double dV = 0.0;
					std::memcpy( &dV, pui8C + sPos, 8 );
					std::memcpy( &iIns.ui64Operand, pui8C + sPos, 8 );
					std::snprintf( szBuf, sizeof( szBuf ), _DEC_S_E996540C___17g.c_str(), dV );
					iIns.wsOperand = Narrow( szBuf );
					sPos += 8;
					break;
				}
				case MX_O_BR1 : {
					if ( !(bOk = fNeed( 1 )) ) { break; }
					const int64_t i64T = int64_t( sPos + 1 ) + int8_t( pui8C[sPos] );
					sPos += 1;
					iIns.ui64Operand = uint64_t( i64T );
					iIns.vTargets.push_back( uint32_t( i64T ) );
					iIns.wsOperand = Label( uint64_t( i64T ) & 0xFFFFFFFF );
					break;
				}
				case MX_O_BR4 : {
					if ( !(bOk = fNeed( 4 )) ) { break; }
					const int64_t i64T = int64_t( sPos + 4 ) + int32_t( Le32( pui8C + sPos ) );
					sPos += 4;
					iIns.ui64Operand = uint64_t( i64T );
					iIns.vTargets.push_back( uint32_t( i64T ) );
					iIns.wsOperand = Label( uint64_t( i64T ) & 0xFFFFFFFF );
					break;
				}
				case MX_O_METHOD : {}
				case MX_O_FIELD : {}
				case MX_O_TYPE : {}
				case MX_O_TOKEN : {}
				case MX_O_SIG : {}
				case MX_O_STRING : {
					if ( !(bOk = fNeed( 4 )) ) { break; }
					const uint32_t ui32Tok = Le32( pui8C + sPos );
					sPos += 4;
					iIns.ui64Operand = ui32Tok;
					if ( iIns.ui8Operand == MX_O_SIG && (ui32Tok >> 24) == MX_T_STANDALONESIG ) { iIns.wsOperand = SignatureText( Value( MX_T_STANDALONESIG, ui32Tok & 0xFFFFFF, 0 ), _cContext ); }
					else { iIns.wsOperand = TokenText( ui32Tok ); }
					if ( iIns.wsOperand.empty() ) { iIns.wsOperand = Hex( ui32Tok, 8 ); }
					break;
				}
				case MX_O_SWITCH : {
					if ( !(bOk = fNeed( 4 )) ) { break; }
					const uint32_t ui32N = Le32( pui8C + sPos );
					sPos += 4;
					if ( uint64_t( ui32N ) * 4 > sSize - sPos ) {
						bOk = false;
						break;
					}
					const size_t sBase = sPos + size_t( ui32N ) * 4;
					std::vector<std::wstring> vLabels;
					for ( uint32_t I = 0; I < ui32N; ++I ) {
						const int64_t i64T = int64_t( sBase ) + int32_t( Le32( pui8C + sPos ) );
						sPos += 4;
						iIns.vTargets.push_back( uint32_t( i64T ) );
						if ( vLabels.size() < 64 ) { vLabels.push_back( Label( uint64_t( i64T ) & 0xFFFFFFFF ) ); }
					}
					iIns.ui64Operand = ui32N;
					iIns.wsOperand = std::wstring( 1, L'(' );
					for ( size_t I = 0; I < vLabels.size(); ++I ) {
						if ( I ) { iIns.wsOperand += _DEC_WS_43865999___; }
						iIns.wsOperand += vLabels[I];
					}
					if ( ui32N > vLabels.size() ) { iIns.wsOperand += _DEC_WS_CC71007E______; }
					iIns.wsOperand.push_back( L')' );
					break;
				}
				default : { break; }
			}
			if ( !bOk ) {
				iIns.ui8Operand = MX_O_INVALID;
				iIns.wsOperand = _DEC_WS_8A469245__truncated_;
				sPos = sSize;
			}
			iIns.ui32Size = uint32_t( sPos - iIns.ui32Offset );
			iIns.ui8Size = uint8_t( std::min<uint32_t>( iIns.ui32Size, 255 ) );
			vRet.push_back( iIns );
		}
		return vRet;
	}

	/**
	 * Gets the local variables of a body as text.
	 *
	 * \param _mbBody The body.
	 * \param _cContext The generic context.
	 * \return Returns one entry per local.
	 **/
	std::vector<std::wstring> CPeDotNet::Locals( const MX_METHOD_BODY &_mbBody, const MX_CONTEXT &_cContext ) const {
		std::vector<std::wstring> vRet;
		if ( (_mbBody.ui32LocalSig >> 24) != MX_T_STANDALONESIG ) { return vRet; }
		std::vector<uint8_t> vSig;
		if ( !Blob( Value( MX_T_STANDALONESIG, _mbBody.ui32LocalSig & 0xFFFFFF, 0 ), vSig ) || vSig.size() < 2 || vSig[0] != 0x07 ) { return vRet; }
		size_t sPos = 1;
		uint32_t ui32Count = 0;
		const uint8_t ui8B = vSig[1];
		if ( (ui8B & 0x80) == 0 ) {
			ui32Count = ui8B;
			sPos = 2;
		}
		else if ( (ui8B & 0xC0) == 0x80 && vSig.size() >= 3 ) {
			ui32Count = (uint32_t( ui8B & 0x3F ) << 8) | vSig[2];
			sPos = 3;
		}
		else { return vRet; }
		for ( uint32_t I = 0; I < ui32Count && I < 65536; ++I ) {
			const std::wstring wsT = SigType( vSig.data(), vSig.size(), sPos, _cContext, 0 );
			if ( wsT.empty() ) { break; }
			vRet.push_back( wsT );
		}
		return vRet;
	}

	/**
	 * Gets the name of an opcode.
	 *
	 * \param _ui16Opcode The opcode (0xFExx for two-byte opcodes).
	 * \return Returns the name, or an empty string for an undefined opcode.
	 **/
	std::wstring CPeDotNet::OpcodeName( uint16_t _ui16Opcode ) {
		const std::wstring wsChunks1[8] = { _DEC_WS_0C6D6053_nop_break_ldarg_0_ldarg_1_ldarg_2_ldarg_3_ldloc_0_ldloc_1_ldloc_2_ldloc_3_stloc_0_stloc_1_stloc_2_stloc_3_ldarg_s_ldarga_s_starg_s_ldloc_s_ldloca_s_stloc_s_ldnull_ldc_i4_m1_ldc_i4_0_ldc_i4_1_ldc_i4_2_ldc_i4_3_ldc_i4_4_ldc_i4_5_ldc_i4_6_ldc_i4_7_ldc_i4_8_ldc_i4_s, _DEC_WS_14A51A60_ldc_i4_ldc_i8_ldc_r4_ldc_r8__dup_pop_jmp_call_calli_ret_br_s_brfalse_s_brtrue_s_beq_s_bge_s_bgt_s_ble_s_blt_s_bne_un_s_bge_un_s_bgt_un_s_ble_un_s_blt_un_s_br_brfalse_brtrue_beq_bge_bgt_ble_blt, _DEC_WS_F3FBFE59_bne_un_bge_un_bgt_un_ble_un_blt_un_switch_ldind_i1_ldind_u1_ldind_i2_ldind_u2_ldind_i4_ldind_u4_ldind_i8_ldind_i_ldind_r4_ldind_r8_ldind_ref_stind_ref_stind_i1_stind_i2_stind_i4_stind_i8_stind_r4_stind_r8_add_sub_mul_div_div_un_rem_rem_un_and, _DEC_WS_3F10DA90_or_xor_shl_shr_shr_un_neg_not_conv_i1_conv_i2_conv_i4_conv_i8_conv_r4_conv_r8_conv_u4_conv_u8_callvirt_cpobj_ldobj_ldstr_newobj_castclass_isinst_conv_r_un___unbox_throw_ldfld_ldflda_stfld_ldsfld_ldsflda, _DEC_WS_75A2830B_stsfld_stobj_conv_ovf_i1_un_conv_ovf_i2_un_conv_ovf_i4_un_conv_ovf_i8_un_conv_ovf_u1_un_conv_ovf_u2_un_conv_ovf_u4_un_conv_ovf_u8_un_conv_ovf_i_un_conv_ovf_u_un_box_newarr_ldlen_ldelema_ldelem_i1_ldelem_u1_ldelem_i2_ldelem_u2_ldelem_i4_ldelem_u4_ldelem_i8_ldelem_i_ldelem_r4_ldelem_r8_ldelem_ref_stelem_i_stelem_i1_stelem_i2_stelem_i4_stelem_i8, _DEC_WS_C35F6F32_stelem_r4_stelem_r8_stelem_ref_ldelem_stelem_unbox_any______________conv_ovf_i1_conv_ovf_u1_conv_ovf_i2_conv_ovf_u2_conv_ovf_i4_conv_ovf_u4_conv_ovf_i8_conv_ovf_u8_____, _DEC_WS_41418B4B___refanyval_ckfinite___mkrefany__________ldtoken_conv_u2_conv_u1_conv_i_conv_ovf_i_conv_ovf_u_add_ovf_add_ovf_un_mul_ovf_mul_ovf_un_sub_ovf_sub_ovf_un_endfinally_leave_leave_s_stind_i, _DEC_WS_842D2486_conv_u };
		const std::wstring wsChunks2[1] = { _DEC_WS_64A4F297_arglist_ceq_cgt_cgt_un_clt_clt_un_ldftn_ldvirtftn__ldarg_ldarga_starg_ldloc_ldloca_stloc_localloc__endfilter_unaligned__volatile__tail__initobj_constrained__cpblk_initblk_no__rethrow__sizeof_refanytype_readonly_ };

		const bool bTwo = (_ui16Opcode & 0xFF00) == 0xFE00;
		const uint32_t ui32Idx = _ui16Opcode & 0xFF;
		if ( bTwo ? ui32Idx >= 0x1F : (_ui16Opcode > 0xE0) ) { return std::wstring(); }
		const std::wstring & wsChunk = bTwo ? wsChunks2[ui32Idx / 32] : wsChunks1[ui32Idx / 32];
		uint32_t ui32Field = ui32Idx % 32;
		size_t sStart = 0;
		while ( ui32Field && sStart != std::wstring::npos ) {
			sStart = wsChunk.find( L',', sStart );
			if ( sStart != std::wstring::npos ) { ++sStart; }
			--ui32Field;
		}
		if ( sStart == std::wstring::npos ) { return std::wstring(); }
		const size_t sEnd = wsChunk.find( L',', sStart );
		return wsChunk.substr( sStart, sEnd == std::wstring::npos ? std::wstring::npos : sEnd - sStart );
	}

	/**
	 * Gets the operand type of an opcode.
	 *
	 * \param _ui16Opcode The opcode.
	 * \return Returns MX_OPERAND (MX_O_INVALID for an undefined opcode).
	 **/
	uint8_t CPeDotNet::OpcodeOperand( uint16_t _ui16Opcode ) {
		if ( (_ui16Opcode & 0xFF00) == 0xFE00 ) { return (_ui16Opcode & 0xFF) < 0x1F ? g_ui8Ops2[_ui16Opcode & 0xFF] : uint8_t( MX_O_INVALID ); }
		return _ui16Opcode <= 0xE0 ? g_ui8Ops1[_ui16Opcode] : uint8_t( MX_O_INVALID );
	}

}	// namespace mx
