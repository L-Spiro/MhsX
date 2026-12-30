#include "MXDisasmPs2VuFormatter.h"
#include "../Strings/MXStringDecoder.h"

#include <cstring>


namespace mx {

	namespace {

		/** The column, counted from the first operand, of the lower instruction. */
		constexpr size_t											sLowerColumn = 26;

		/** The character that pads the upper operands (not trimmed by the listing). */
		constexpr wchar_t											wcPad = wchar_t( 0x00A0 );

	}	// namespace

	CDisasmPs2VuFormatter::CDisasmPs2VuFormatter() {
	}
	CDisasmPs2VuFormatter::~CDisasmPs2VuFormatter() {
	}

	// == Functions.
	/**
	 * Formats an instruction pair.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text.
	 * \return Returns true if the instruction was formatted.
	 **/
	bool CDisasmPs2VuFormatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( _diInstruction.ui8Size < 8 ) { return false; }
			const MX_NAMES & nNames = Names();
			const uint32_t ui32Lower = uint32_t( _diInstruction.ui8Bytes[0] ) | (uint32_t( _diInstruction.ui8Bytes[1] ) << 8) |
				(uint32_t( _diInstruction.ui8Bytes[2] ) << 16) | (uint32_t( _diInstruction.ui8Bytes[3] ) << 24);
			const uint32_t ui32Upper = uint32_t( _diInstruction.ui8Bytes[4] ) | (uint32_t( _diInstruction.ui8Bytes[5] ) << 8) |
				(uint32_t( _diInstruction.ui8Bytes[6] ) << 16) | (uint32_t( _diInstruction.ui8Bytes[7] ) << 24);
			const uint8_t ui8UpMn = uint8_t( _diInstruction.ui32Mnemonic );
			const uint8_t ui8UpForm = uint8_t( _diInstruction.ui32Form & 0xFF );
			const uint8_t ui8LowForm = uint8_t( (_diInstruction.ui32Form >> 8) & 0xFF );
			const uint8_t ui8UpOps = uint8_t( (_diInstruction.ui32Form >> 16) & 0xFF );
			const uint8_t ui8LowMn = uint8_t( (_diInstruction.ui32Form >> 24) & 0xFF );
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			const bool bValid = !(_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) && ui8UpMn < CDisasmPs2Vu::MX_M_TOTAL && ui8LowMn < CDisasmPs2Vu::MX_M_TOTAL;
			if ( !bValid ) {
				AppendToken( _dtText, nNames.vMnemonics.size() ? std::wstring( nNames.vMnemonics[0] ) : std::wstring(), MX_DTK_MNEMONIC, MX_DHL_BAD );
				return true;
			}

			std::wstring wsMn = OperationName( ui32Upper, ui8UpMn, ui8UpForm, false, _dfoOptions.ui8MnemonicCase );
			const uint32_t ui32Bits[5] = { CDisasmPs2Vu::MX_U_I, CDisasmPs2Vu::MX_U_E, CDisasmPs2Vu::MX_U_M, CDisasmPs2Vu::MX_U_D, CDisasmPs2Vu::MX_U_T };
			for ( size_t I = 0; I < 5 && I < nNames.swsFlags.size(); ++I ) {
				if ( !(ui32Upper & ui32Bits[I]) || I == 0 ) { continue; }
				wsMn.push_back( L'[' );
				wsMn.push_back( nNames.swsFlags[I] );
				wsMn.push_back( L']' );
				ApplyCase( wsMn, wsMn.size() - 2, _dfoOptions.ui8MnemonicCase == MX_DCA_UPPER ? uint8_t( MX_DCA_UPPER ) : uint8_t( MX_DCA_LOWER ) );
			}
			AppendToken( _dtText, wsMn, MX_DTK_MNEMONIC, ui8Highlight );
			AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
			const size_t sOperandStart = _dtText.wsText.size();
			AppendOperands( _diInstruction, ui32Upper, ui8UpMn, ui8UpForm, 0, ui8UpOps, _dfoOptions, _pdsSymbols, _dtText );
			const size_t sUsed = _dtText.wsText.size() - sOperandStart;
			std::wstring wsPad( sUsed + 2 < sLowerColumn ? sLowerColumn - sUsed : 2, wcPad );
			AppendToken( _dtText, wsPad, MX_DTK_TEXT );

			const bool bLowerNop = ui8LowMn == CDisasmPs2Vu::MX_M_MOVE && !CDisasmPs2Vu::Dest( ui32Lower ) && (_dfoOptions.ui64Flags & MX_DFO_PSEUDO_INSTRUCTIONS);
			if ( bLowerNop ) {
				std::wstring wsNop = nNames.swsLowerNop;
				ApplyCase( wsNop, 0, _dfoOptions.ui8MnemonicCase );
				AppendToken( _dtText, wsNop, MX_DTK_MNEMONIC, ui8Highlight );
				return true;
			}
			AppendToken( _dtText, OperationName( ui32Lower, ui8LowMn, ui8LowForm, false, _dfoOptions.ui8MnemonicCase ), MX_DTK_MNEMONIC, ui8Highlight );
			const uint8_t ui8LowOps = _diInstruction.ui8OperandCount > ui8UpOps ? uint8_t( _diInstruction.ui8OperandCount - ui8UpOps ) : uint8_t( 0 );
			if ( ui8LowOps ) {
				AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
				AppendOperands( _diInstruction, ui32Lower, ui8LowMn, ui8LowForm, ui8UpOps, ui8LowOps, _dfoOptions, _pdsSymbols, _dtText );
			}
			return true;
		}
		catch ( ... ) {
			_dtText.Clear();
			return false;
		}
	}

	/**
	 * Gets the default options.
	 *
	 * \return Returns the options.
	 **/
	MX_DIS_FORMAT_OPTIONS CDisasmPs2VuFormatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoRet;
		dfoRet.ui32Syntax = MX_DSY_NATIVE;
		dfoRet.ui8HexStyle = MX_DHS_C;
		dfoRet.ui8MnemonicCase = MX_DCA_LOWER;
		dfoRet.ui8RegisterCase = MX_DCA_LOWER;
		dfoRet.ui8KeywordCase = MX_DCA_LOWER;
		dfoRet.ui8HexCase = MX_DCA_UPPER;
		dfoRet.i32NegativeLimit = INT32_MIN;
		dfoRet.ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_NEGATIVE_DISPLACEMENTS | MX_DFO_HIGHLIGHT_OPERANDS |
			MX_DFO_DUMP | MX_DFO_PSEUDO_INSTRUCTIONS | MX_DFO_SIGNED_IMMEDIATES;
		return dfoRet;
	}

	/**
	 * Gets the decoded names (decoded once, on first use).
	 *
	 * \return Returns the names.
	 **/
	const CDisasmPs2VuFormatter::MX_NAMES & CDisasmPs2VuFormatter::Names() {
		static const MX_NAMES nNamesStatic = []() {
			MX_NAMES nNames;
			try {
				AddNames( _DEC_WS_0C816A6A_____ADD_SUB_MADD_MSUB_MAX_MINI_MUL_OPMSUB_ADDA_SUBA_MADDA_MSUBA_MULA_OPMULA_ITOF0_ITOF4_ITOF12_ITOF15_FTOI0_FTOI4_FTOI12_FTOI15_ABS_CLIP_NOP_LQ_SQ_ILW_ISW_IADDIU_ISUBIU_FCEQ_FCSET_FCAND_FCOR_FSEQ_FSSET_FSAND_FSOR_FMEQ_FMAND_FMOR_FCGET_B_BAL_JR_JALR_IBEQ_IBNE_IBLTZ_IBGTZ_IBLEZ_IBGEZ_IADD_ISUB_IADDI_IAND_IOR_MOVE_MR32_LQI_SQI_LQD_SQD_DIV_SQRT_RSQRT_WAITQ_MTIR_MFIR_ILWR_ISWR_RNEXT_RGET_RINIT_RXOR_MFP_XTOP_XITOP_XGKICK_ESADD_ERSADD_ELENG_ERLENG_EATANxy_EATANxz_ESUM_ERCPR_ESQRT_ERSQRT_ESIN_EATAN_EEXP_WAITP_LOI_CALLMS_CALLMSR, nNames.vMnemonics );
				AddNames( _DEC_WS_600D8A0D_Status_MAC_Clip_vi19_R_I_Q_vi23_vi24_vi25_TPC_CMSAR0_FBRST_VPU_STAT_vi30_CMSAR1, nNames.vControl );
				nNames.swsFields = _DEC_WS_CF5E7153_xyzw;
				nNames.swsVf = _DEC_WS_9C6D08E2_vf;
				nNames.swsVi = _DEC_WS_0CD21573_vi;
				nNames.swsAcc = _DEC_WS_2C3F7083_acc;
				nNames.swsQ = _DEC_WS_F500AE27_q;
				nNames.swsI = _DEC_WS_E66C3671_i;
				nNames.swsR = _DEC_WS_6C09FF9D_r;
				nNames.swsP = _DEC_WS_82079EB1_p;
				nNames.swsPc = _DEC_WS_BA5D5BEB_pc;
				nNames.swsFlags = _DEC_WS_480EA6E5_iemdt;
				nNames.swsLowerNop = _DEC_WS_0F68396C_nop;
			}
			catch ( ... ) {}
			return nNames;
		}();
		return nNamesStatic;
	}

	/**
	 * Gets the name of a VU register.
	 *
	 * \param _ui32Id The CDisasmPs2Vu::MX_REGISTERS ID.
	 * \param _i16Lane The selected field, or -1.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name (empty if the ID is not a VU register).
	 **/
	std::wstring CDisasmPs2VuFormatter::RegisterName( uint32_t _ui32Id, int16_t _i16Lane, uint8_t _ui8Case ) {
		std::wstring wsRet;
		try {
			const MX_NAMES & nNames = Names();
			auto fNumber = [&]( uint32_t _ui32Value ) {
				wsRet.push_back( wchar_t( L'0' + (_ui32Value / 10) % 10 ) );
				wsRet.push_back( wchar_t( L'0' + _ui32Value % 10 ) );
			};
			if ( _ui32Id >= CDisasmPs2Vu::MX_R_VF0 && _ui32Id < CDisasmPs2Vu::MX_R_VI0 ) {
				wsRet = nNames.swsVf;
				fNumber( _ui32Id - CDisasmPs2Vu::MX_R_VF0 );
			}
			else if ( _ui32Id >= CDisasmPs2Vu::MX_R_VI0 && _ui32Id < CDisasmPs2Vu::MX_R_STATUS ) {
				wsRet = nNames.swsVi;
				fNumber( _ui32Id - CDisasmPs2Vu::MX_R_VI0 );
			}
			else if ( _ui32Id >= CDisasmPs2Vu::MX_R_STATUS && _ui32Id < CDisasmPs2Vu::MX_R_ACC ) {
				const size_t sIdx = _ui32Id - CDisasmPs2Vu::MX_R_STATUS;
				if ( sIdx < nNames.vControl.size() ) { wsRet = nNames.vControl[sIdx]; }
			}
			else {
				switch ( _ui32Id ) {
					case CDisasmPs2Vu::MX_R_ACC : { wsRet = nNames.swsAcc; break; }
					case CDisasmPs2Vu::MX_R_P : { wsRet = nNames.swsP; break; }
					case CDisasmPs2Vu::MX_R_PC : { wsRet = nNames.swsPc; break; }
					default : { return wsRet; }
				}
			}
			switch ( _ui32Id ) {
				case CDisasmPs2Vu::MX_R_Q : { wsRet = nNames.swsQ; break; }
				case CDisasmPs2Vu::MX_R_I : { wsRet = nNames.swsI; break; }
				case CDisasmPs2Vu::MX_R_R : { wsRet = nNames.swsR; break; }
				default : {}
			}
			if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
			if ( _i16Lane >= 0 && _i16Lane < 4 && nNames.swsFields.size() >= 4 ) { wsRet.push_back( nNames.swsFields[size_t( _i16Lane )] ); }
		}
		catch ( ... ) { wsRet.clear(); }
		return wsRet;
	}

	/**
	 * Gets the mnemonic of an operation, with its broadcast, Q, or I suffix and its destination mask.
	 *
	 * \param _ui32Word The word.
	 * \param _ui8Mnemonic The CDisasmPs2Vu::MX_MNEMONICS value.
	 * \param _ui8Form The CDisasmPs2Vu::MX_FORMS value.
	 * \param _bMacro True to add the V of macro mode.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the mnemonic.
	 **/
	std::wstring CDisasmPs2VuFormatter::OperationName( uint32_t _ui32Word, uint8_t _ui8Mnemonic, uint8_t _ui8Form, bool _bMacro, uint8_t _ui8Case ) {
		std::wstring wsRet;
		try {
			const MX_NAMES & nNames = Names();
			if ( _ui8Mnemonic >= nNames.vMnemonics.size() || nNames.swsFields.size() < 4 ) { return wsRet; }
			if ( _bMacro && nNames.swsVf.size() ) { wsRet.push_back( nNames.swsVf[0] ); }
			wsRet += nNames.vMnemonics[_ui8Mnemonic];
			if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
			switch ( _ui8Form ) {
				case CDisasmPs2Vu::MX_F_U_BC : {}
				case CDisasmPs2Vu::MX_F_UA_BC : {
					wsRet.push_back( nNames.swsFields[_ui32Word & 3] );
					break;
				}
				case CDisasmPs2Vu::MX_F_U_Q : {}
				case CDisasmPs2Vu::MX_F_UA_Q : {
					wsRet += nNames.swsQ;
					break;
				}
				case CDisasmPs2Vu::MX_F_U_I : {}
				case CDisasmPs2Vu::MX_F_UA_I : {
					wsRet += nNames.swsI;
					break;
				}
				case CDisasmPs2Vu::MX_F_U_CLIP : {
					wsRet.push_back( nNames.swsFields[3] );
					break;
				}
				default : {}
			}
			if ( CDisasmPs2Vu::HasDest( _ui8Mnemonic ) ) {
				wsRet.push_back( L'.' );
				const uint8_t ui8Dest = CDisasmPs2Vu::Dest( _ui32Word );
				for ( uint32_t I = 0; I < 4; ++I ) {
					if ( ui8Dest & (8U >> I) ) { wsRet.push_back( nNames.swsFields[I] ); }
				}
			}
		}
		catch ( ... ) { wsRet.clear(); }
		return wsRet;
	}

	/**
	 * Appends the operands of an operation.
	 *
	 * \param _diInstruction The instruction.
	 * \param _ui32Word The word.
	 * \param _ui8Mnemonic The CDisasmPs2Vu::MX_MNEMONICS value.
	 * \param _ui8Form The CDisasmPs2Vu::MX_FORMS value.
	 * \param _ui8First The index of the operation's first operand in _diInstruction.
	 * \param _ui8Count The number of the operation's operands.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text.
	 **/
	void CDisasmPs2VuFormatter::AppendOperands( const MX_DIS_INSTRUCTION &_diInstruction, uint32_t /*_ui32Word*/, uint8_t /*_ui8Mnemonic*/, uint8_t /*_ui8Form*/,
		uint8_t _ui8First, uint8_t _ui8Count, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) {
		const uint8_t ui8RegCase = _dfoOptions.ui8RegisterCase;
		const uint8_t ui8Highlight = HighlightOf( _diInstruction );
		for ( uint8_t I = 0; I < _ui8Count && size_t( _ui8First ) + I < _diInstruction.ui8OperandCount && size_t( _ui8First ) + I < MX_DL_MAX_OPERANDS; ++I ) {
			const uint8_t ui8Op = uint8_t( _ui8First + I );
			const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[ui8Op];
			if ( I ) {
				AppendToken( _dtText, std::wstring( 1, L',' ), MX_DTK_SEPARATOR, MX_DHL_PLAIN, ui8Op );
				if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT ); }
			}
			switch ( doOp.ui8Kind ) {
				case MX_DOK_REGISTER : {
					AppendToken( _dtText, RegisterName( doOp.rRegister.ui32Id, doOp.i16Lane, ui8RegCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, ui8Op );
					break;
				}
				case MX_DOK_IMMEDIATE : {
					std::wstring wsNum;
					if ( doOp.ui8DataKind == MX_DDK_FLOAT32 ) {
						float fValue;
						const uint32_t ui32Bits = uint32_t( doOp.ui64Value );
						std::memcpy( &fValue, &ui32Bits, sizeof( fValue ) );
						FormatFloat( fValue, wsNum );
						AppendToken( _dtText, wsNum, MX_DTK_FLOAT, MX_DHL_PLAIN, ui8Op );
						break;
					}
					uint8_t ui8Token = MX_DTK_IMMEDIATE;
					bool bAddress = false;
					if ( OperandOverride( _diInstruction, ui8Op, doOp.ui64Value, doOp.ui32SizeBits, _dfoOptions, _pdsSymbols, wsNum, ui8Token, bAddress ) ) {
						AppendToken( _dtText, wsNum, ui8Token, MX_DHL_PLAIN, ui8Op );
						break;
					}
					FormatNumber( doOp.ui64Value, doOp.ui32SizeBits ? doOp.ui32SizeBits : 32, (doOp.ui32Flags & MX_DOF_SIGNED) != 0, true, _dfoOptions, wsNum );
					AppendToken( _dtText, wsNum, MX_DTK_IMMEDIATE, MX_DHL_PLAIN, ui8Op );
					break;
				}
				case MX_DOK_MEMORY : {
					const MX_DIS_MEMORY & dmMem = doOp.mMemory;
					const std::wstring wsBase = RegisterName( dmMem.rBase.ui32Id, -1, ui8RegCase );
					if ( dmMem.ui32Flags & MX_DMF_DISPLACEMENT ) {
						std::wstring wsNum;
						FormatNumber( uint64_t( dmMem.i64Displacement ), 16, true, false, _dfoOptions, wsNum );
						AppendToken( _dtText, wsNum, MX_DTK_IMMEDIATE, MX_DHL_MEMORY, ui8Op );
					}
					AppendToken( _dtText, std::wstring( 1, L'(' ), MX_DTK_MEMORY_OPEN, MX_DHL_MEMORY, ui8Op );
					if ( dmMem.ui32Flags & MX_DMF_PRE_DECREMENT ) { AppendToken( _dtText, std::wstring( 2, L'-' ), MX_DTK_OPERATOR, MX_DHL_MEMORY, ui8Op ); }
					AppendToken( _dtText, wsBase, MX_DTK_REGISTER, MX_DHL_MEMORY, ui8Op );
					if ( dmMem.ui32Flags & MX_DMF_POST_INCREMENT ) { AppendToken( _dtText, std::wstring( 2, L'+' ), MX_DTK_OPERATOR, MX_DHL_MEMORY, ui8Op ); }
					AppendToken( _dtText, std::wstring( 1, L')' ), MX_DTK_MEMORY_CLOSE, MX_DHL_MEMORY, ui8Op );
					break;
				}
				case MX_DOK_ADDRESS : {
					AppendAddress( doOp.ui64Value, 16, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, ui8Op );
					break;
				}
				default : {}
			}
		}
	}

	/**
	 * Appends a code address (a symbol if there is one).
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Bits The size of the address, in bits.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text.
	 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasmPs2VuFormatter::AppendAddress( uint64_t _ui64Address, uint32_t _ui32Bits, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_TEXT &_dtText, uint8_t _ui8Highlight, uint8_t _ui8Operand ) {
		if ( _pdsSymbols && (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) ) {
			CSecureWString swsName;
			int64_t i64Offset = 0;
			if ( _pdsSymbols->AddressToSymbol( _ui64Address, swsName, i64Offset ) && swsName.size() && i64Offset == 0 ) {
				AppendToken( _dtText, swsName, MX_DTK_SYMBOL, _ui8Highlight, _ui8Operand );
				return;
			}
		}
		std::wstring wsNum;
		MX_DIS_FORMAT_OPTIONS dfoCopy = _dfoOptions;
		dfoCopy.ui64Flags |= MX_DFO_LEADING_ZEROS;
		FormatNumber( _ui64Address, _ui32Bits, false, false, dfoCopy, wsNum );
		AppendToken( _dtText, wsNum, MX_DTK_ADDRESS, _ui8Highlight, _ui8Operand );
	}

	/**
	 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
	 *
	 * \param _swsNames The names.
	 * \param _vList The list.
	 **/
	void CDisasmPs2VuFormatter::AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList ) {
		CSecureWString swsCur;
		for ( size_t I = 0; I <= _swsNames.size(); ++I ) {
			if ( I == _swsNames.size() || _swsNames[I] == L'|' ) {
				_vList.push_back( swsCur );
				swsCur.clear();
			}
			else { swsCur.push_back( _swsNames[I] ); }
		}
	}

}	// namespace mx
