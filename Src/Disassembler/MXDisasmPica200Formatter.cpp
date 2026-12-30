#include "MXDisasmPica200Formatter.h"
#include "../Strings/MXStringDecoder.h"


namespace mx {

	CDisasmPica200Formatter::CDisasmPica200Formatter() {
	}
	CDisasmPica200Formatter::~CDisasmPica200Formatter() {
	}

	// == Functions.
	/**
	 * Formats an instruction.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText Receives the text.
	 * \return Returns true if the instruction was formatted.
	 **/
	bool CDisasmPica200Formatter::Format( const MX_DIS_INSTRUCTION &_diInstruction, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols, MX_DIS_TEXT &_dtText ) const {
		_dtText.Clear();
		try {
			if ( _dfoOptions.ui64Flags & MX_DFO_DUMP ) { FormatDump( _diInstruction, _dfoOptions, _dtText.wsDump ); }
			if ( _diInstruction.ui8Size < 4 ) { return false; }
			const MX_NAMES & nNames = Names();
			const uint8_t ui8Highlight = HighlightOf( _diInstruction );
			const uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
			if ( (_diInstruction.ui32Errors & MX_DER_BAD_OPCODE) || ui32Mn == CDisasmPica200::MX_M_INVALID || ui32Mn >= CDisasmPica200::MX_M_TOTAL ) {
				AppendToken( _dtText, MnemonicName( CDisasmPica200::MX_M_INVALID, MX_DCA_AS_DEFINED ), MX_DTK_MNEMONIC, MX_DHL_BAD );
				return true;
			}
			AppendToken( _dtText, MnemonicName( ui32Mn, _dfoOptions.ui8MnemonicCase ), MX_DTK_MNEMONIC, ui8Highlight );
			const uint8_t ui8Count = _diInstruction.ui8ExplicitOperands;
			if ( !ui8Count ) { return true; }

			std::wstring wsPart;
			if ( (_dfoOptions.ui64Flags & MX_DFO_TAB_ARGUMENTS) && _dtText.wsText.size() < _dfoOptions.ui8OperandColumn ) {
				wsPart.assign( _dfoOptions.ui8OperandColumn - _dtText.wsText.size(), L' ' );
			}
			else { wsPart.push_back( L' ' ); }
			AppendToken( _dtText, wsPart, MX_DTK_TEXT );
			const uint8_t ui8RegCase = _dfoOptions.ui8RegisterCase;
			const bool bAliases = (_dfoOptions.ui64Flags & MX_DFO_SYMBOLS) != 0;
			auto fText = [&]( wchar_t _wcChar, uint8_t _ui8Kind, uint8_t _ui8Op ) {
				AppendToken( _dtText, std::wstring( 1, _wcChar ), _ui8Kind, MX_DHL_PLAIN, _ui8Op );
			};
			auto fSep = [&]( uint8_t _ui8Op ) {
				AppendToken( _dtText, std::wstring( 1, L',' ), MX_DTK_SEPARATOR, MX_DHL_PLAIN, _ui8Op );
				if ( _dfoOptions.ui64Flags & MX_DFO_SPACE_AFTER_COMMA ) { AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT ); }
			};
			auto fKeyword = [&]( std::wstring _wsKey, uint8_t _ui8Op ) {
				ApplyCase( _wsKey, 0, _dfoOptions.ui8KeywordCase );
				AppendToken( _dtText, _wsKey, MX_DTK_KEYWORD, MX_DHL_PLAIN, _ui8Op );
			};
			auto fNumber = [&]( uint64_t _ui64Value, uint8_t _ui8Op ) {
				AppendToken( _dtText, std::to_wstring( _ui64Value ), MX_DTK_IMMEDIATE, MX_DHL_PLAIN, _ui8Op );
			};
			auto fFlag = [&]( bool _bNot, uint32_t _ui32Which, uint8_t _ui8Op ) {
				if ( _bNot ) { fText( L'!', MX_DTK_TEXT, _ui8Op ); }
				const size_t sIdx = 5 + _ui32Which;
				if ( sIdx < nNames.vSpecial.size() ) {
					std::wstring wsFlag = nNames.vSpecial[sIdx];
					if ( ui8RegCase != MX_DCA_AS_DEFINED ) { ApplyCase( wsFlag, 0, ui8RegCase ); }
					AppendToken( _dtText, wsFlag, MX_DTK_REGISTER, MX_DHL_PLAIN, _ui8Op );
				}
			};

			uint8_t ui8DestMask = 0xF;
			for ( uint8_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
				if ( doOp.ui8Kind == MX_DOK_REGISTER && (doOp.ui32Flags & MX_DOF_DESTINATION) ) { ui8DestMask = uint8_t( doOp.ui64Selector & 0xF ); }
			}
			uint32_t ui32Source = 0;
			for ( uint8_t I = 0; I < ui8Count; ++I ) {
				const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
				if ( I ) { fSep( I ); }
				switch ( doOp.ui8Kind ) {
					case MX_DOK_REGISTER : {
						const uint32_t ui32Id = doOp.rRegister.ui32Id;
						const bool bVector = doOp.ui16Elements != 0;
						if ( doOp.ui32Flags & MX_DOF_NEGATED ) { fText( bVector ? L'-' : L'!', MX_DTK_TEXT, I ); }
						uint32_t ui32Offset = 0;
						bool bArray = false;
						const MX_DIS_REGISTER_ALIAS * pdraAlias = bAliases ? FindAlias( m_pdddData, ui32Id, _diInstruction.ui64Address, ui32Offset, bArray ) : nullptr;
						const bool bIndexed = (doOp.ui32Flags & MX_DOF_INDEXED) && doOp.mMemory.rIndex.Valid();
						if ( pdraAlias ) {
							AppendToken( _dtText, pdraAlias->wsName, MX_DTK_REGISTER, MX_DHL_PLAIN, I );
							if ( bArray && !bIndexed ) {
								std::wstring wsIdx( 1, L'[' );
								wsIdx += std::to_wstring( ui32Offset );
								wsIdx.push_back( L']' );
								AppendToken( _dtText, wsIdx, MX_DTK_TEXT, MX_DHL_PLAIN, I );
							}
						}
						else { AppendToken( _dtText, RegisterName( ui32Id, ui8RegCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, I ); }
						if ( bIndexed ) {
							fText( L'[', MX_DTK_MEMORY_OPEN, I );
							AppendToken( _dtText, RegisterName( doOp.mMemory.rIndex.ui32Id, ui8RegCase ), MX_DTK_REGISTER, MX_DHL_PLAIN, I );
							if ( pdraAlias && ui32Offset ) {
								fText( L'+', MX_DTK_TEXT, I );
								fNumber( ui32Offset, I );
							}
							fText( L']', MX_DTK_MEMORY_CLOSE, I );
						}
						if ( !(doOp.ui64Selector & CDisasmPica200::MX_SB_KNOWN) ) { break; }
						std::wstring wsSuffix;
						if ( doOp.ui32Flags & MX_DOF_DESTINATION ) {
							const uint8_t ui8Mask = uint8_t( doOp.ui64Selector & 0xF );
							if ( ui32Id == CDisasmPica200::MX_R_A0 ) {
								if ( ui8Mask & 0x8 ) { wsSuffix.push_back( L'x' ); }
								if ( ui8Mask & 0x4 ) { wsSuffix.push_back( L'y' ); }
							}
							else { wsSuffix = MaskText( ui8Mask ); }
						}
						else if ( bVector ) { wsSuffix = SwizzleText( uint8_t( doOp.ui64Selector & 0xFF ), CDisasmPica200::SourceComponents( uint8_t( ui32Mn ), ui32Source++, ui8DestMask ) ); }
						if ( !wsSuffix.empty() ) {
							wsSuffix.insert( wsSuffix.begin(), L'.' );
							ApplyCase( wsSuffix, 0, ui8RegCase );
							AppendToken( _dtText, wsSuffix, MX_DTK_TEXT, MX_DHL_PLAIN, I );
						}
						break;
					}
					case MX_DOK_IMMEDIATE : {
						fNumber( doOp.ui64Value, I );
						break;
					}
					case MX_DOK_ADDRESS : {
						AppendAddress( doOp.ui64Value, _dfoOptions, _pdsSymbols, _dtText, ui8Highlight, I );
						break;
					}
					case MX_DOK_OPTION : {
						switch ( doOp.ui64Selector ) {
							case CDisasmPica200::MX_OK_DESCRIPTOR : {
								fKeyword( std::wstring( nNames.swsDesc ), I );
								AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
								fNumber( doOp.ui64Value, I );
								break;
							}
							case CDisasmPica200::MX_OK_CONDITION : {
								const bool bNotX = !(doOp.ui64Value & 8), bNotY = !(doOp.ui64Value & 4);
								const uint32_t ui32Op = uint32_t( doOp.ui64Value & 3 );
								if ( ui32Op == CDisasmPica200::MX_CO_Y ) {
									fFlag( bNotY, 1, I );
									break;
								}
								fFlag( bNotX, 0, I );
								if ( ui32Op == CDisasmPica200::MX_CO_X ) { break; }
								AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
								AppendToken( _dtText, ui32Op == CDisasmPica200::MX_CO_AND ? nNames.swsAnd : nNames.swsOr, MX_DTK_TEXT, MX_DHL_PLAIN, I );
								AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT );
								fFlag( bNotY, 1, I );
								break;
							}
							case CDisasmPica200::MX_OK_COMPARE : {
								if ( doOp.ui64Value < nNames.vCompares.size() ) { fKeyword( std::wstring( nNames.vCompares[size_t( doOp.ui64Value )] ), I ); }
								else { fNumber( doOp.ui64Value, I ); }
								break;
							}
							case CDisasmPica200::MX_OK_EMIT : {
								bool bFirst = true;
								for ( uint32_t J = 0; J < 2 && J < nNames.vEmit.size(); ++J ) {
									if ( !(doOp.ui64Value & (1ULL << J)) ) { continue; }
									if ( !bFirst ) { AppendToken( _dtText, std::wstring( 1, L' ' ), MX_DTK_TEXT ); }
									bFirst = false;
									fKeyword( std::wstring( nNames.vEmit[J] ), I );
								}
								break;
							}
							default : {
								fNumber( doOp.ui64Value, I );
								break;
							}
						}
						break;
					}
					default : {}
				}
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
	MX_DIS_FORMAT_OPTIONS CDisasmPica200Formatter::DefaultOptions() {
		MX_DIS_FORMAT_OPTIONS dfoRet;
		dfoRet.ui32Syntax = MX_DSY_NATIVE;
		dfoRet.ui8HexStyle = MX_DHS_C;
		dfoRet.ui8MnemonicCase = MX_DCA_LOWER;
		dfoRet.ui8RegisterCase = MX_DCA_AS_DEFINED;
		dfoRet.ui8KeywordCase = MX_DCA_LOWER;
		dfoRet.ui8HexCase = MX_DCA_UPPER;
		dfoRet.ui64Flags = MX_DFO_SPACE_AFTER_COMMA | MX_DFO_SYMBOLS | MX_DFO_COMMENTS | MX_DFO_HIGHLIGHT_OPERANDS | MX_DFO_DUMP;
		return dfoRet;
	}

	/**
	 * Gets the decoded names (decoded once, on first use).
	 *
	 * \return Returns the names.
	 **/
	const CDisasmPica200Formatter::MX_NAMES & CDisasmPica200Formatter::Names() {
		static const MX_NAMES nNamesStatic = []() {
			MX_NAMES nNames;
			try {
				AddNames( _DEC_WS_82B08A4E_____add_dp3_dp4_dph_dst_ex2_lg2_litp_mul_sge_slt_flr_max_min_rcp_rsq_mova_mov_dphi_dsti_sgei_slti_break_nop_end_breakc_call_callc_callu_ifu_ifc_loop_emit_setemit_jmpc_jmpu_cmp_madi_mad, nNames.vMnemonics );
				AddNames( _DEC_WS_B44DB7F4_v_r_c_o_b_i, nNames.vPrefixes );
				AddNames( _DEC_WS_EB9500F8_a0_a0_x_a0_y_aL_cmp_cmp_x_cmp_y_pc, nNames.vSpecial );
				AddNames( _DEC_WS_1DC80BAB_eq_ne_lt_le_gt_ge, nNames.vCompares );
				AddNames( _DEC_WS_D82B1F3E_prim_inv, nNames.vEmit );
				nNames.swsComponents = _DEC_WS_CF5E7153_xyzw;
				nNames.swsAnd = _DEC_WS_500A1426___;
				nNames.swsOr = _DEC_WS_9BE01912___;
				nNames.swsDesc = _DEC_WS_0BB5AC54_desc;
			}
			catch ( ... ) {}
			return nNames;
		}();
		return nNamesStatic;
	}

	/**
	 * Gets the name of a register.
	 *
	 * \param _ui32Id The CDisasmPica200::MX_REGISTERS ID.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name (empty if the ID is not a register).
	 **/
	std::wstring CDisasmPica200Formatter::RegisterName( uint32_t _ui32Id, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		std::wstring wsRet;
		auto fNumbered = [&]( size_t _sPrefix, uint32_t _ui32Number ) {
			if ( _sPrefix < nNames.vPrefixes.size() ) { wsRet = nNames.vPrefixes[_sPrefix]; }
			wsRet += std::to_wstring( _ui32Number );
		};
		if ( _ui32Id < CDisasmPica200::MX_R_R0 ) { fNumbered( 0, _ui32Id ); }
		else if ( _ui32Id < CDisasmPica200::MX_R_C0 ) { fNumbered( 1, _ui32Id - CDisasmPica200::MX_R_R0 ); }
		else if ( _ui32Id < CDisasmPica200::MX_R_O0 ) { fNumbered( 2, _ui32Id - CDisasmPica200::MX_R_C0 ); }
		else if ( _ui32Id < CDisasmPica200::MX_R_O0 + 16 ) { fNumbered( 3, _ui32Id - CDisasmPica200::MX_R_O0 ); }
		else if ( _ui32Id >= CDisasmPica200::MX_R_B0 && _ui32Id < CDisasmPica200::MX_R_B0 + 16 ) { fNumbered( 4, _ui32Id - CDisasmPica200::MX_R_B0 ); }
		else if ( _ui32Id >= CDisasmPica200::MX_R_I0 && _ui32Id < CDisasmPica200::MX_R_I0 + 4 ) { fNumbered( 5, _ui32Id - CDisasmPica200::MX_R_I0 ); }
		else {
			size_t sIdx = SIZE_MAX;
			if ( _ui32Id >= CDisasmPica200::MX_R_A0 && _ui32Id <= CDisasmPica200::MX_R_AL ) { sIdx = _ui32Id - CDisasmPica200::MX_R_A0; }
			else if ( _ui32Id >= CDisasmPica200::MX_R_CMP && _ui32Id <= CDisasmPica200::MX_R_CMPY ) { sIdx = 4 + (_ui32Id - CDisasmPica200::MX_R_CMP); }
			else if ( _ui32Id == CDisasmPica200::MX_R_PC ) { sIdx = 7; }
			if ( sIdx < nNames.vSpecial.size() ) { wsRet = nNames.vSpecial[sIdx]; }
		}
		if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		return wsRet;
	}

	/**
	 * Gets the name of a mnemonic.
	 *
	 * \param _ui32Mnemonic The CDisasmPica200::MX_MNEMONICS.
	 * \param _ui8Case The MX_DIS_CASE.
	 * \return Returns the name.
	 **/
	std::wstring CDisasmPica200Formatter::MnemonicName( uint32_t _ui32Mnemonic, uint8_t _ui8Case ) {
		const MX_NAMES & nNames = Names();
		std::wstring wsRet;
		if ( _ui32Mnemonic < nNames.vMnemonics.size() ) { wsRet = nNames.vMnemonics[_ui32Mnemonic]; }
		if ( _ui8Case != MX_DCA_AS_DEFINED ) { ApplyCase( wsRet, 0, _ui8Case ); }
		return wsRet;
	}

	/**
	 * Gets the text of a swizzle (empty for xyzw, one letter if all four components are the same).
	 *
	 * \param _ui8Swizzle The swizzle (bits 7-6: x).
	 * \return Returns the text, without the dot.
	 **/
	std::wstring CDisasmPica200Formatter::SwizzleText( uint8_t _ui8Swizzle, uint8_t _ui8Used ) {
		std::wstring wsRet;
		const MX_NAMES & nNames = Names();
		if ( nNames.swsComponents.size() < 4 || !(_ui8Used & 0xF) ) { return wsRet; }
		uint32_t ui32Comps[4];
		bool bMoved = false;
		for ( uint32_t I = 0; I < 4; ++I ) {
			ui32Comps[I] = (_ui8Swizzle >> (6 - I * 2)) & 3;
			if ( (_ui8Used & (8U >> I)) && ui32Comps[I] != I ) { bMoved = true; }
		}
		if ( !bMoved ) { return wsRet; }
		for ( uint32_t L = 1; L <= 4; ++L ) {
			int32_t i32Last = -1;
			bool bOk = true;
			for ( uint32_t I = L - 1; I < 4 && bOk; ++I ) {
				if ( !(_ui8Used & (8U >> I)) ) { continue; }
				if ( i32Last < 0 ) { i32Last = int32_t( ui32Comps[I] ); }
				else if ( uint32_t( i32Last ) != ui32Comps[I] ) { bOk = false; }
			}
			if ( !bOk ) { continue; }
			const uint32_t ui32Tail = i32Last >= 0 ? uint32_t( i32Last ) : ui32Comps[L-1];
			for ( uint32_t I = 0; I + 1 < L; ++I ) {
				uint32_t ui32Comp = ui32Tail;
				for ( uint32_t J = I; J + 1 < L; ++J ) {
					if ( _ui8Used & (8U >> J) ) {
						ui32Comp = ui32Comps[J];
						break;
					}
				}
				wsRet.push_back( nNames.swsComponents[ui32Comp] );
			}
			wsRet.push_back( nNames.swsComponents[ui32Tail] );
			return wsRet;
		}
		return wsRet;
	}

	/**
	 * Gets the text of a destination mask (empty for xyzw).
	 *
	 * \param _ui8Mask The mask (bit 3: x).
	 * \return Returns the text, without the dot.
	 **/
	std::wstring CDisasmPica200Formatter::MaskText( uint8_t _ui8Mask ) {
		std::wstring wsRet;
		if ( (_ui8Mask & 0xF) == 0xF ) { return wsRet; }
		const MX_NAMES & nNames = Names();
		if ( nNames.swsComponents.size() < 4 ) { return wsRet; }
		for ( uint32_t I = 0; I < 4; ++I ) {
			if ( _ui8Mask & (8U >> I) ) { wsRet.push_back( nNames.swsComponents[I] ); }
		}
		return wsRet;
	}

	/**
	 * Finds the name of a register in the program's data.
	 *
	 * \param _pdddData The data, or nullptr.
	 * \param _ui32Id The register ID.
	 * \param _ui32Offset Receives the position of the register in its named run.
	 * \param _bArray Receives true if the run holds more than one register.
	 * \return Returns the alias, or nullptr.
	 **/
	const MX_DIS_REGISTER_ALIAS * CDisasmPica200Formatter::FindAlias( const MX_DIS_DECODER_DATA * _pdddData, uint32_t _ui32Id, uint64_t _ui64Address, uint32_t &_ui32Offset, bool &_bArray ) {
		_ui32Offset = 0;
		_bArray = false;
		if ( !_pdddData ) { return nullptr; }
		for ( const auto & draThis : _pdddData->vAliases ) {
			if ( _ui32Id >= draThis.ui32First && _ui32Id <= draThis.ui32Last && !draThis.wsName.empty() && AliasApplies( (*_pdddData), draThis, _ui64Address ) ) {
				_ui32Offset = _ui32Id - draThis.ui32First;
				_bArray = draThis.ui32Last != draThis.ui32First;
				return &draThis;
			}
		}
		return nullptr;
	}

	/**
	 * Determines whether a name applies at an address.
	 *
	 * \param _pdddData The data.
	 * \param _draAlias The name.
	 * \param _ui64Address The address of the instruction.
	 * \return Returns true if the name's range holds the address, or if it has no range and no range holds the address.
	 **/
	bool CDisasmPica200Formatter::AliasApplies( const MX_DIS_DECODER_DATA &_pdddData, const MX_DIS_REGISTER_ALIAS &_draAlias, uint64_t _ui64Address ) {
		if ( _draAlias.ui64CodeEnd ) { return _ui64Address >= _draAlias.ui64CodeStart && _ui64Address < _draAlias.ui64CodeEnd; }
		for ( const auto & draThis : _pdddData.vAliases ) {
			if ( draThis.ui64CodeEnd && _ui64Address >= draThis.ui64CodeStart && _ui64Address < draThis.ui64CodeEnd ) { return false; }
		}
		return true;
	}

	/**
	 * Appends an address, or the symbol at it.
	 *
	 * \param _ui64Address The address.
	 * \param _dfoOptions The options.
	 * \param _pdsSymbols Names of addresses, or nullptr.
	 * \param _dtText The text.
	 * \param _ui8Highlight The MX_DIS_HIGHLIGHT.
	 * \param _ui8Operand The operand.
	 **/
	void CDisasmPica200Formatter::AppendAddress( uint64_t _ui64Address, const MX_DIS_FORMAT_OPTIONS &_dfoOptions, const CDisasmSymbols * _pdsSymbols,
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
		FormatNumber( _ui64Address, 16, false, false, dfoCopy, wsNum );
		AppendToken( _dtText, wsNum, MX_DTK_ADDRESS, _ui8Highlight, _ui8Operand );
	}

	/**
	 * Splits a list of names separated by | (keeping empty names) and adds them to a list.
	 *
	 * \param _swsNames The names.
	 * \param _vList The list.
	 **/
	void CDisasmPica200Formatter::AddNames( const CSecureWString &_swsNames, std::vector<CSecureWString> &_vList ) {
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
