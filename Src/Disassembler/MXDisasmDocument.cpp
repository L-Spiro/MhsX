#include "MXDisasmDocument.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmExpression.h"

#include <algorithm>
#include <cwctype>


namespace mx {

	namespace {

		/**
		 * Converts UTF-16 (or UTF-32, where wchar_t is 32 bits) text to UTF-8.
		 *
		 * \param _wsText The text.
		 * \return Returns the UTF-8 text.
		 **/
		std::string															WideToUtf8( const std::wstring &_wsText ) {
			std::string sRet;
			for ( size_t I = 0; I < _wsText.size(); ++I ) {
				uint32_t ui32C = uint32_t( _wsText[I] );
				if ( ui32C >= 0xD800 && ui32C <= 0xDBFF && I + 1 < _wsText.size() && uint32_t( _wsText[I+1] ) >= 0xDC00 && uint32_t( _wsText[I+1] ) <= 0xDFFF ) {
					ui32C = 0x10000 + ((ui32C - 0xD800) << 10) + (uint32_t( _wsText[I+1] ) - 0xDC00);
					++I;
				}
				if ( ui32C < 0x80 ) { sRet.push_back( char( ui32C ) ); }
				else if ( ui32C < 0x800 ) {
					sRet.push_back( char( 0xC0 | (ui32C >> 6) ) );
					sRet.push_back( char( 0x80 | (ui32C & 0x3F) ) );
				}
				else if ( ui32C < 0x10000 ) {
					sRet.push_back( char( 0xE0 | (ui32C >> 12) ) );
					sRet.push_back( char( 0x80 | ((ui32C >> 6) & 0x3F) ) );
					sRet.push_back( char( 0x80 | (ui32C & 0x3F) ) );
				}
				else {
					sRet.push_back( char( 0xF0 | (ui32C >> 18) ) );
					sRet.push_back( char( 0x80 | ((ui32C >> 12) & 0x3F) ) );
					sRet.push_back( char( 0x80 | ((ui32C >> 6) & 0x3F) ) );
					sRet.push_back( char( 0x80 | (ui32C & 0x3F) ) );
				}
			}
			return sRet;
		}

		/**
		 * Converts UTF-8 text to UTF-16 (or UTF-32, where wchar_t is 32 bits).
		 *
		 * \param _sText The text.
		 * \return Returns the text, or an empty string if _sText is not valid UTF-8.
		 **/
		std::wstring														Utf8ToWide( const std::string &_sText ) {
			std::wstring wsRet;
			for ( size_t I = 0; I < _sText.size(); ) {
				const uint8_t ui8B = uint8_t( _sText[I] );
				uint32_t ui32C = 0;
				size_t sLen = 0;
				if ( ui8B < 0x80 ) { ui32C = ui8B; sLen = 1; }
				else if ( (ui8B & 0xE0) == 0xC0 ) { ui32C = ui8B & 0x1F; sLen = 2; }
				else if ( (ui8B & 0xF0) == 0xE0 ) { ui32C = ui8B & 0x0F; sLen = 3; }
				else if ( (ui8B & 0xF8) == 0xF0 ) { ui32C = ui8B & 0x07; sLen = 4; }
				else { return std::wstring(); }
				if ( I + sLen > _sText.size() ) { return std::wstring(); }
				for ( size_t J = 1; J < sLen; ++J ) {
					const uint8_t ui8N = uint8_t( _sText[I+J] );
					if ( (ui8N & 0xC0) != 0x80 ) { return std::wstring(); }
					ui32C = (ui32C << 6) | (ui8N & 0x3F);
				}
				I += sLen;
				if ( sizeof( wchar_t ) == 2 && ui32C >= 0x10000 ) {
					ui32C -= 0x10000;
					wsRet.push_back( wchar_t( 0xD800 + (ui32C >> 10) ) );
					wsRet.push_back( wchar_t( 0xDC00 + (ui32C & 0x3FF) ) );
				}
				else { wsRet.push_back( wchar_t( ui32C ) ); }
			}
			return wsRet;
		}

		/**
		 * Class CDocIdentifiers
		 * \brief Gives expressions the symbols of a document and, optionally, the registers of its CPU.
		 **/
		class CDocIdentifiers : public CDisasmIdentifiers {
		public :
			CDocIdentifiers( const CDisasmDocument &_ddDoc, const CDisasmDocument::MX_CPU * _pcCpu ) :
				m_ddDoc( _ddDoc ),
				m_pcCpu( _pcCpu ) {
			}


			// == Functions.
			/**
			 * Gets the value of a name.
			 *
			 * \param _sName The name (UTF-8).
			 * \param _ui64Value Receives the value.
			 * \return Returns true if the name is known.
			 **/
			virtual bool													ResolveIdentifier( const std::string &_sName, uint64_t &_ui64Value ) const override {
				return m_ddDoc.ResolveIdentifier( _sName, m_pcCpu, _ui64Value );
			}

			/**
			 * Reads memory.
			 *
			 * \param _ui64Address The address of the first byte.
			 * \param _pvDst Receives the bytes.
			 * \param _sSize The number of bytes to read.
			 * \return Returns true if every byte was read.
			 **/
			virtual bool													ReadMemory( uint64_t _ui64Address, void * _pvDst, size_t _sSize ) const override {
				return m_ddDoc.ReadMemory( _ui64Address, _pvDst, _sSize );
			}


		protected :
			// == Members.
			/** The document. */
			const CDisasmDocument &											m_ddDoc;
			/** The registers, or nullptr. */
			const CDisasmDocument::MX_CPU *									m_pcCpu;
		};

	}	// namespace

	CDisasmDocument::CDisasmDocument() {
		try {
			m_swsPrefixes[0] = _DEC_WS_A6EB3F95_sub_;
			m_swsPrefixes[1] = _DEC_WS_A63B6FBB_loc_;
			m_swsPrefixes[2] = _DEC_WS_83412F2D_byte_;
			m_swsPrefixes[3] = _DEC_WS_43A5726F_word_;
			m_swsPrefixes[4] = _DEC_WS_A720699D_dword_;
			m_swsPrefixes[5] = _DEC_WS_F43BFAB5_qword_;
			m_swsPrefixes[6] = _DEC_WS_91A950BC_jpt_;
			m_swsEntries[0] = _DEC_WS_915C9049_Reset;
			m_swsEntries[1] = _DEC_WS_CF92B1A4_NMI;
			m_swsEntries[2] = _DEC_WS_14EB31E9_IRQ;
			m_swsEntries[3] = _DEC_WS_EAE0B274_Entry;
			m_swsCommentText[0] = _DEC_WS_F87D0F1A__vector;
			m_swsCommentText[1] = _DEC_WS_37848FE2_undocumented_opcode;
			m_swsCommentText[2] = _DEC_WS_C3F3BA15_unreadable;
			m_swsCommentText[3] = _DEC_WS_ADF5F579__more;
			m_swsCommentText[4] = _DEC_WS_9D4ECE1D_import;
			m_swsCommentText[5] = _DEC_WS_BE43EFCA_does_not_return;
			m_swsCommentText[6] = _DEC_WS_3C0B83E6_switch__;
			m_swsCommentText[7] = _DEC_WS_6C575003__cases;
			m_swsCommentText[8] = _DEC_WS_EE7903C5_case_;
			m_swsCommentText[9] = _DEC_WS_B9429FE4_entry_;
			Split( _DEC_WS_BEE906D4_Call_Jump_Branch_Read_Write_Read_Write_Pointer_Indirect_Jump_Vector_Offset_Switch, m_vXrefKinds );
			Split( _DEC_WS_D1AFBDBA_ExitProcess_ExitThread_FreeLibraryAndExitThread_FreeLibraryAndExitThreadStub_RtlExitUserProcess_RtlExitUserThread_RaiseFailFastException_FatalExit_FatalAppExitA_FatalAppExitW_exit_Exit_quick_exit_abort_amsg_exit_invalid_parameter_noinfo_noreturn_invoke_watson_report_gsfailure_report_rangecheckfailure_report_securityfailure_std_terminate_terminate_purecall_CxxThrowException_longjmp_siglongjmp_longjmp_chk_stack_chk_fail_chk_fail_fortify_fail_assert_fail_assert_rtn_err_errx_verr_verrx_pthread_exit_cxa_throw_cxa_rethrow_cxa_bad_cast_cxa_bad_typeid_cxa_pure_virtual_cxa_deleted_virtual_cxa_call_unexpected_Unwind_Resume_libc_start_main, m_vNoReturnNames );
			Split( _DEC_WS_377EE2A6___imp____X__std____terminate____unexpected__, m_vNoReturnMangled );
			Split( _DEC_WS_E07262C7_PPUCTRL_PPUMASK_PPUSTATUS_OAMADDR_OAMDATA_PPUSCROLL_PPUADDR_PPUDATA_SQ1_VOL_SQ1_SWEEP_SQ1_LO_SQ1_HI_SQ2_VOL_SQ2_SWEEP_SQ2_LO_SQ2_HI_TRI_LINEAR___TRI_LO_TRI_HI_NOISE_VOL___NOISE_LO_NOISE_HI_DMC_FREQ_DMC_RAW_DMC_START_DMC_LEN_OAMDMA_SND_CHN_JOY1_JOY2, m_vHardware );
		}
		catch ( ... ) {}
	}
	CDisasmDocument::~CDisasmDocument() {
	}

	// == Functions.
	/**
	 * Sets the source (taking ownership) and analyzes its first code space.
	 *
	 * \param _upSource The source.
	 **/
	void CDisasmDocument::SetSource( std::unique_ptr<CDisasmSource> _upSource ) {
		Close();
		m_upSource = std::move( _upSource );
		if ( !m_upSource ) { return; }
		SetSpace( m_upSource->FirstCodeSpace() );
	}

	/**
	 * Closes the source and forgets everything.
	 **/
	void CDisasmDocument::Close() {
		m_upSource.reset();
		m_sSpace = 0;
		m_sSpaceInfo = CDisasmSource::MX_SPACE();
		m_bCode = false;
		m_bHardware = false;
		m_upArch.reset();
		m_daAnalysis.Clear();
		m_vLines.clear();
		m_mSourceNames.clear();
		m_mSourceAddresses.clear();
		m_vSourceSymbols.clear();
		m_mLabels.clear();
		m_mComments.clear();
		m_mOverrides.clear();
		m_sKnownCode.clear();
		m_sHintCode.clear();
		++m_ui64Revision;
	}

	/**
	 * Views another space.
	 *
	 * \param _sSpace The index of the space.
	 * \return Returns true if the space is valid.
	 **/
	bool CDisasmDocument::SetSpace( size_t _sSpace ) {
		if ( !m_upSource ) { return false; }
		CDisasmSource::MX_SPACE sSpace;
		if ( !m_upSource->Space( _sSpace, sSpace ) ) { return false; }
		if ( _sSpace != m_sSpace ) {
			m_sKnownCode.clear();
			m_sHintCode.clear();
		}
		m_sSpace = _sSpace;
		m_sSpaceInfo = sSpace;
		m_upArch = CDisasmArch::Create( sSpace.ui32Architecture );
		m_bCode = (sSpace.ui32Flags & CDisasmSource::MX_SF_CODE) && m_upArch;
		if ( !m_upArch ) {
			CDisasmSource::MX_SPACE sCode;
			if ( m_upSource->Space( m_upSource->FirstCodeSpace(), sCode ) ) { m_upArch = CDisasmArch::Create( sCode.ui32Architecture ); }
			if ( !m_upArch ) { m_upArch = CDisasmArch::Create( MX_DA_6502 ); }
		}
		m_bHardware = m_bCode && (sSpace.ui32Flags & CDisasmSource::MX_SF_CPU_BUS) && sSpace.ui32Architecture == MX_DA_2A03;
		m_dfoOptions = m_upArch ? m_upArch->DefaultOptions() : MX_DIS_FORMAT_OPTIONS();
		ApplyCaseOptions();
		LoadSourceSymbols();
		Reanalyze();
		return true;
	}

	/**
	 * Selects a bank of the space being viewed and analyzes again.
	 *
	 * \param _ui32Bank The bank.
	 * \return Returns true if the bank was selected.
	 **/
	bool CDisasmDocument::SetBank( uint32_t _ui32Bank ) {
		if ( !m_upSource || !m_upSource->SetBank( m_sSpace, _ui32Bank ) ) { return false; }
		Reanalyze();
		return true;
	}

	/**
	 * Reads the source again and analyzes the space being viewed.
	 **/
	void CDisasmDocument::Reanalyze() {
		std::vector<uint8_t> vBytes, vReadable;
		Snapshot( vBytes, vReadable );
		Analyze( std::move( vBytes ), std::move( vReadable ) );
	}

	/**
	 * Reads a live source again and analyzes again if anything that matters changed.
	 *
	 * \return Returns an MX_REFRESH value.
	 **/
	uint32_t CDisasmDocument::RefreshLive() {
		if ( !m_upSource || !m_upSource->Live() ) { return MX_R_NONE; }
		try {
			if ( m_upSource->Refresh() ) {
				if ( !m_upSource->Spaces() ) {
					m_sSpaceInfo = CDisasmSource::MX_SPACE();
					m_bCode = false;
					m_daAnalysis.Clear();
					BuildLines();
					return MX_R_ANALYSIS;
				}
				size_t sSpace = SIZE_MAX;
				CDisasmSource::MX_SPACE sCandidate;
				for ( size_t I = 0; I < m_upSource->Spaces(); ++I ) {
					if ( m_upSource->Space( I, sCandidate ) && sCandidate.ui32Region == m_sSpaceInfo.ui32Region && sCandidate.ui64First == m_sSpaceInfo.ui64First ) {
						sSpace = I;
						break;
					}
				}
				if ( sSpace == SIZE_MAX ) { sSpace = m_upSource->FirstCodeSpace(); }
				SetSpace( sSpace );
				return MX_R_ANALYSIS;
			}
			std::vector<uint8_t> vBytes, vReadable;
			Snapshot( vBytes, vReadable );
			if ( m_daAnalysis.SameBytes( vBytes, vReadable ) ) { return MX_R_NONE; }
			if ( m_daAnalysis.PatchBytes( vBytes, vReadable ) ) {
				BuildLines();
				return MX_R_BYTES;
			}
			Analyze( std::move( vBytes ), std::move( vReadable ) );
			return MX_R_ANALYSIS;
		}
		catch ( ... ) { return MX_R_NONE; }
	}

	/**
	 * Sets the options (and analyzes again if needed).
	 *
	 * \param _ui32Options MX_OPTIONS.
	 **/
	void CDisasmDocument::SetOptions( uint32_t _ui32Options ) {
		const uint32_t ui32Changed = m_ui32Options ^ _ui32Options;
		m_ui32Options = _ui32Options;
		ApplyCaseOptions();
		if ( ui32Changed & MX_O_UNDOCUMENTED ) { Reanalyze(); }
		else { ++m_ui64Revision; }
	}

	/**
	 * Finds the line that shows an address (the instruction, data, or gap line, not a label).
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the line, or SIZE_MAX.
	 **/
	size_t CDisasmDocument::LineOf( uint64_t _ui64Address ) const {
		auto aIt = std::upper_bound( m_vLines.begin(), m_vLines.end(), _ui64Address, []( uint64_t _ui64A, const MX_LINE &_lR ) { return _ui64A < _lR.ui64Address; } );
		if ( aIt == m_vLines.begin() ) { return SIZE_MAX; }
		--aIt;
		if ( aIt->ui64Size && _ui64Address - aIt->ui64Address < aIt->ui64Size ) { return size_t( aIt - m_vLines.begin() ); }
		return SIZE_MAX;
	}

	/**
	 * Finds the first line at an address (including the separator and label lines above it).
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the line, or SIZE_MAX.
	 **/
	size_t CDisasmDocument::FirstLineOf( uint64_t _ui64Address ) const {
		size_t sLine = LineOf( _ui64Address );
		if ( sLine == SIZE_MAX ) { return SIZE_MAX; }
		const uint64_t ui64Start = m_vLines[sLine].ui64Address;
		if ( ui64Start != _ui64Address ) { return sLine; }
		while ( sLine && m_vLines[sLine-1].ui64Address == ui64Start && !m_vLines[sLine-1].ui64Size ) { --sLine; }
		return sLine;
	}

	/**
	 * Gets the text of a line.
	 *
	 * \param _sLine The index of the line.
	 * \param _ltText Receives the text.
	 * \return Returns false if _sLine is invalid.
	 **/
	bool CDisasmDocument::LineText( size_t _sLine, MX_LINE_TEXT &_ltText ) const {
		_ltText = MX_LINE_TEXT();
		if ( _sLine >= m_vLines.size() ) { return false; }
		try {
			const MX_LINE & lLine = m_vLines[_sLine];
			_ltText.wsAddress = AddressText( lLine.ui64Address, false );
			const CSecureWString swsUser = UserComment( lLine.ui64Address );
			switch ( lLine.ui8Kind ) {
				case MX_LK_GAP : {
					_ltText.wsComment = m_swsCommentText[2];
					_ltText.wsComment.push_back( L':' );
					_ltText.wsComment.push_back( L' ' );
					_ltText.wsComment += AddressText( lLine.ui64Address, true );
					_ltText.wsComment.push_back( wchar_t( 0x2013 ) );
					_ltText.wsComment += AddressText( lLine.ui64Address + lLine.ui64Size - 1, true );
					break;
				}
				case MX_LK_SEPARATOR : {
					_ltText.wsAddress.clear();
					break;
				}
				case MX_LK_LABEL : {
					CSecureWString swsName;
					int64_t i64Off = 0;
					if ( AddressToSymbol( lLine.ui64Address, swsName, i64Off ) && !i64Off ) { _ltText.wsMnemonic = swsName; }
					else { _ltText.wsMnemonic = AddressText( lLine.ui64Address, false ); }
					_ltText.wsMnemonic.push_back( L':' );
					const auto pRange = m_daAnalysis.XrefsTo( lLine.ui64Address );
					const size_t sCount = pRange.second - pRange.first;
					if ( sCount ) {
						const CDisasmAnalysis::MX_XREF & xRef = m_daAnalysis.Xrefs()[pRange.first];
						const uint32_t ui32Func = m_daAnalysis.FunctionAt( xRef.ui64From );
						if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION && m_daAnalysis.Functions()[ui32Func].ui64Start != xRef.ui64From ) {
							_ltText.wsComment = FunctionName( ui32Func );
							_ltText.wsComment.push_back( L'+' );
							AppendHex( _ltText.wsComment, xRef.ui64From - m_daAnalysis.Functions()[ui32Func].ui64Start, 1 );
						}
						else {
							_ltText.wsComment = AddressName( xRef.ui64From );
						}
						_ltText.wsComment.push_back( xRef.ui64From < lLine.ui64Address ? wchar_t( 0x2191 ) : wchar_t( 0x2193 ) );
						if ( xRef.ui8Kind < m_vXrefKinds.size() && !m_vXrefKinds[xRef.ui8Kind].empty() ) {
							_ltText.wsComment.push_back( L' ' );
							_ltText.wsComment.push_back( wchar_t( std::towlower( m_vXrefKinds[xRef.ui8Kind][0] ) ) );
						}
						if ( sCount > 1 ) {
							_ltText.wsComment.push_back( L' ' );
							_ltText.wsComment.push_back( L'+' );
							_ltText.wsComment += std::to_wstring( sCount - 1 );
							_ltText.wsComment += m_swsCommentText[3];
						}
						_ltText.ui64Target = xRef.ui64From;
						_ltText.bTarget = true;
					}
					break;
				}
				case MX_LK_CODE : {
					if ( !m_upArch ) { break; }
					MX_DIS_INSTRUCTION diInstr;
					m_daAnalysis.Decode( m_upArch->Decoder(), lLine.ui64Address, MX_DDL_FULL, diInstr );
					_ltText.wsBytes = BytesText( lLine.ui64Address, diInstr.ui8Size );
					MX_DIS_TEXT dtText;
					m_upArch->Formatter().Format( diInstr, m_dfoOptions, this, dtText );
					size_t sOpStart = dtText.wsText.size();
					size_t sMnemonic = 0;
					for ( size_t I = 0; I < dtText.vTokens.size(); ++I ) {
						if ( dtText.vTokens[I].ui8Kind == MX_DTK_MNEMONIC ) {
							sMnemonic = I;
							break;
						}
					}
					if ( !dtText.vTokens.empty() ) {
						const MX_DIS_TOKEN & dtMn = dtText.vTokens[sMnemonic];
						const size_t sMnEnd = std::min<size_t>( size_t( dtMn.ui32Start ) + dtMn.ui32Length, dtText.wsText.size() );
						_ltText.wsMnemonic = dtText.wsText.substr( dtText.vTokens[0].ui32Start, sMnEnd - std::min<size_t>( dtText.vTokens[0].ui32Start, sMnEnd ) );
						sOpStart = sMnEnd;
						while ( sOpStart < dtText.wsText.size() && dtText.wsText[sOpStart] == L' ' ) { ++sOpStart; }
					}
					if ( sOpStart < dtText.wsText.size() ) {
						_ltText.wsOperands = dtText.wsText.substr( sOpStart );
						for ( size_t I = sMnemonic + 1; I < dtText.vTokens.size(); ++I ) {
							MX_DIS_TOKEN dtTok = dtText.vTokens[I];
							if ( dtTok.ui32Start + dtTok.ui32Length <= sOpStart ) { continue; }
							if ( dtTok.ui32Start < sOpStart ) {
								dtTok.ui32Length -= uint32_t( sOpStart - dtTok.ui32Start );
								dtTok.ui32Start = uint32_t( sOpStart );
							}
							dtTok.ui32Start -= uint32_t( sOpStart );
							_ltText.vTokens.push_back( dtTok );
						}
					}
					_ltText.ui8Highlight = dtText.vTokens.empty() ? uint8_t( MX_DHL_PLAIN ) : dtText.vTokens[sMnemonic].ui8Highlight;
					_ltText.ui8Flow = diInstr.ui8Flow;
					_ltText.bUndocumented = (diInstr.ui64Warnings & (MX_DW_UNDOCUMENTED | MX_DW_UNSTABLE)) != 0;
					if ( diInstr.ui8TargetCount ) {
						_ltText.ui64Target = diInstr.ui64Targets[0];
						_ltText.bTarget = true;
					}
					else {
						for ( uint8_t I = 0; I < diInstr.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) {
							if ( diInstr.oOperands[I].ui8Kind != MX_DOK_MEMORY ) { continue; }
							const MX_DIS_MEMORY & dmMem = diInstr.oOperands[I].mMemory;
							if ( dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN ) {
								_ltText.ui64Target = dmMem.ui64Address;
								_ltText.bTarget = true;
								break;
							}
							if ( (dmMem.ui32Flags & MX_DMF_DISPLACEMENT) && !(dmMem.ui32Flags & MX_DMF_BASE) &&
								!((dmMem.ui32Flags & MX_DMF_SEGMENT_OVERRIDE) && !(dmMem.ui32Flags & MX_DMF_DEFAULT_SEGMENT)) ) {
								_ltText.ui64Target = uint64_t( dmMem.i64Displacement );
								_ltText.bTarget = true;
								break;
							}
						}
					}
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					else if ( diInstr.ui8Flow == MX_DFL_JUMP && !diInstr.ui8TargetCount && m_daAnalysis.TableOfJump( lLine.ui64Address ) ) {
						const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = m_daAnalysis.TableOfJump( lLine.ui64Address );
						_ltText.wsComment = m_swsCommentText[6];
						_ltText.wsComment += std::to_wstring( pjtTable->ui32Count );
						_ltText.wsComment += m_swsCommentText[7];
						_ltText.wsComment.push_back( L' ' );
						_ltText.wsComment.push_back( wchar_t( 0x2192 ) );
						_ltText.wsComment.push_back( L' ' );
						_ltText.wsComment += AddressName( pjtTable->ui64Table );
						_ltText.ui64Target = pjtTable->ui64Table;
						_ltText.bTarget = true;
					}
					else if ( diInstr.ui8Flow == MX_DFL_CALL && ((diInstr.ui8TargetCount && m_daAnalysis.NoReturn( diInstr.ui64Targets[0] )) ||
						(!diInstr.ui8TargetCount && diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
						(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) && m_daAnalysis.NoReturn( diInstr.oOperands[0].mMemory.ui64Address ))) ) {
						_ltText.wsComment = m_swsCommentText[5];
					}
					else if ( diInstr.ui8Flow == MX_DFL_JUMP && !diInstr.ui8TargetCount ) {
						std::vector<CDisasmAnalysis::MX_XREF> vFrom;
						m_daAnalysis.XrefsFrom( lLine.ui64Address, vFrom );
						for ( const auto & xRef : vFrom ) {
							if ( xRef.ui8Kind == CDisasmAnalysis::MX_XK_INDIRECT ) {
								_ltText.wsComment.push_back( wchar_t( 0x2192 ) );
								_ltText.wsComment.push_back( L' ' );
								_ltText.wsComment += AddressName( xRef.ui64To );
								_ltText.ui64Target = xRef.ui64To;
								_ltText.bTarget = true;
								break;
							}
						}
					}
					else if ( _ltText.bUndocumented ) {
						_ltText.wsComment = m_swsCommentText[1];
					}
					break;
				}
				case MX_LK_POINTER : {
					uint64_t ui64Value = 0;
					m_daAnalysis.ReadPointer( lLine.ui64Address, ui64Value );
					_ltText.wsBytes = BytesText( lLine.ui64Address, size_t( lLine.ui64Size ) );
					if ( m_upArch ) { _ltText.wsMnemonic = m_upArch->DataDirective( uint32_t( lLine.ui64Size ) ); }
					CSecureWString swsTarget;
					int64_t i64TargetOff = 0;
					const bool bNamed = AddressToSymbol( ui64Value, swsTarget, i64TargetOff );
					_ltText.wsOperands = AddressName( ui64Value );
					MX_DIS_TOKEN dtTok;
					dtTok.ui32Start = 0;
					dtTok.ui32Length = uint32_t( _ltText.wsOperands.size() );
					dtTok.ui8Kind = bNamed ? uint8_t( MX_DTK_SYMBOL ) : uint8_t( MX_DTK_ADDRESS );
					_ltText.vTokens.push_back( dtTok );
					_ltText.ui64Target = ui64Value;
					_ltText.bTarget = true;
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					else {
						const uint8_t ui8Vector = m_daAnalysis.VectorAt( lLine.ui64Address );
						if ( ui8Vector != CDisasmAnalysis::MX_EK_NONE ) {
							_ltText.wsComment = EntryName( ui8Vector );
							_ltText.wsComment += m_swsCommentText[0];
						}
						else if ( m_mSourceNames.count( lLine.ui64Address ) ) {
							_ltText.wsComment = m_swsCommentText[4];
						}
					}
					break;
				}
				case MX_LK_TABLE : {
					_ltText.wsBytes = BytesText( lLine.ui64Address, size_t( lLine.ui64Size ) );
					if ( m_upArch ) { _ltText.wsMnemonic = m_upArch->DataDirective( uint32_t( lLine.ui64Size ) ); }
					const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = m_daAnalysis.TableAt( lLine.ui64Address );
					if ( !pjtTable || !pjtTable->ui8EntryBytes ) { break; }
					const uint32_t ui32Index = uint32_t( (lLine.ui64Address - pjtTable->ui64Table) / pjtTable->ui8EntryBytes );
					uint64_t ui64Target = 0;
					if ( m_daAnalysis.TableTarget( (*pjtTable), ui32Index, ui64Target ) ) {
						CSecureWString swsTarget;
						int64_t i64TargetOff = 0;
						const bool bNamed = AddressToSymbol( ui64Target, swsTarget, i64TargetOff );
						_ltText.wsOperands = AddressName( ui64Target );
						MX_DIS_TOKEN dtTok;
						dtTok.ui32Start = 0;
						dtTok.ui32Length = uint32_t( _ltText.wsOperands.size() );
						dtTok.ui8Kind = bNamed ? uint8_t( MX_DTK_SYMBOL ) : uint8_t( MX_DTK_ADDRESS );
						_ltText.vTokens.push_back( dtTok );
						_ltText.ui64Target = ui64Target;
						_ltText.bTarget = true;
					}
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					else {
						_ltText.wsComment = m_swsCommentText[pjtTable->ui64IndexTable ? 9 : 8];
						_ltText.wsComment += std::to_wstring( ui32Index );
					}
					break;
				}
				case MX_LK_FILL : {
					uint8_t ui8V = 0;
					ReadByte( lLine.ui64Address, ui8V );
					_ltText.wsBytes = BytesText( lLine.ui64Address, 1 );
					_ltText.wsBytes.push_back( L' ' );
					_ltText.wsBytes.push_back( wchar_t( 0x00D7 ) );
					_ltText.wsBytes += std::to_wstring( lLine.ui64Size );
					if ( m_upArch ) { m_upArch->FillText( lLine.ui64Size, ui8V, _ltText.wsMnemonic, _ltText.wsOperands, _ltText.vTokens ); }
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					break;
				}
				default : {
					_ltText.wsBytes = BytesText( lLine.ui64Address, size_t( std::min<uint64_t>( lLine.ui64Size, 8 ) ) );
					if ( m_upArch ) { _ltText.wsMnemonic = m_upArch->DataDirective( 1 ); }
					std::wstring wsAscii;
					for ( uint64_t I = 0; I < lLine.ui64Size; ++I ) {
						uint8_t ui8V = 0;
						ReadByte( lLine.ui64Address + I, ui8V );
						if ( I ) {
							_ltText.wsOperands.push_back( L',' );
							_ltText.wsOperands.push_back( L' ' );
						}
						MX_DIS_TOKEN dtTok;
						dtTok.ui32Start = uint32_t( _ltText.wsOperands.size() );
						AppendNumber( _ltText.wsOperands, ui8V, 2 );
						dtTok.ui32Length = uint32_t( _ltText.wsOperands.size() ) - dtTok.ui32Start;
						dtTok.ui8Kind = MX_DTK_IMMEDIATE;
						_ltText.vTokens.push_back( dtTok );
						wsAscii.push_back( (ui8V >= 0x20 && ui8V < 0x7F) ? wchar_t( ui8V ) : wchar_t( 0x00B7 ) );
					}
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					else if ( !m_bCode ) {
						_ltText.wsComment = wsAscii;
					}
				}
			}
			return true;
		}
		catch ( ... ) {
			_ltText = MX_LINE_TEXT();
			return false;
		}
	}

	/**
	 * Decodes the instruction at an address (from the snapshot).
	 *
	 * \param _ui64Address The address.
	 * \param _diInstruction Receives the instruction.
	 * \return Returns true if an instruction was decoded.
	 **/
	bool CDisasmDocument::Decode( uint64_t _ui64Address, MX_DIS_INSTRUCTION &_diInstruction ) const {
		if ( !m_bCode || !m_upArch ) {
			_diInstruction = MX_DIS_INSTRUCTION();
			return false;
		}
		m_daAnalysis.Decode( m_upArch->Decoder(), _ui64Address, MX_DDL_FULL, _diInstruction );
		return _diInstruction.ui8Size != 0 && !(_diInstruction.ui32Errors & MX_DER_TRUNCATED);
	}

	/**
	 * Translates the instruction at an address into LS-code.
	 *
	 * \param _ui64Address The address.
	 * \param _tTranslation Receives the translation.
	 * \return Returns false if there is no instruction or the instruction set has no translation.
	 **/
	bool CDisasmDocument::Lift( uint64_t _ui64Address, CLsCode::MX_TRANSLATION &_tTranslation ) const {
		_tTranslation = CLsCode::MX_TRANSLATION();
		if ( !m_upArch || !m_upArch->Lifter() ) { return false; }
		MX_DIS_INSTRUCTION diInstr;
		if ( !Decode( _ui64Address, diInstr ) ) { return false; }
		try {
			return m_upArch->Lifter()->Lift( diInstr, _tTranslation );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Formats an instruction.
	 *
	 * \param _diInstruction The instruction.
	 * \param _dtText Receives the text.
	 * \return Returns true if the instruction was formatted.
	 **/
	bool CDisasmDocument::Format( const MX_DIS_INSTRUCTION &_diInstruction, MX_DIS_TEXT &_dtText ) const {
		return m_bCode && m_upArch && m_upArch->Formatter().Format( _diInstruction, m_dfoOptions, this, _dtText );
	}

	/**
	 * Describes the form of an instruction (its addressing mode, or its operand and address sizes).
	 *
	 * \param _diInstruction The instruction.
	 * \return Returns the description.
	 **/
	CSecureWString CDisasmDocument::FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const {
		return m_upArch ? m_upArch->FormName( _diInstruction ) : CSecureWString();
	}

	/**
	 * Gets the key of user data at an address of the space being viewed.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the key.
	 **/
	CDisasmDocument::MX_KEY CDisasmDocument::KeyOf( uint64_t _ui64Address ) const {
		MX_KEY kKey;
		kKey.ui32Space = m_sSpaceInfo.ui32Region;
		kKey.ui32Bank = m_upSource ? m_upSource->BankAt( m_sSpace, _ui64Address ) : uint32_t( CDisasmSource::MX_SV_NO_BANK );
		kKey.ui64Address = _ui64Address;
		return kKey;
	}

	/**
	 * Gets the user's label at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the label, or an empty string.
	 **/
	CSecureWString CDisasmDocument::UserLabel( uint64_t _ui64Address ) const {
		auto aIt = m_mLabels.find( KeyOf( _ui64Address ) );
		return aIt == m_mLabels.end() ? CSecureWString() : aIt->second;
	}

	/**
	 * Sets or removes (with an empty name) the user's label at an address.
	 *
	 * \param _ui64Address The address.
	 * \param _swsName The name.
	 * \return Returns false if the name is not a valid label.
	 **/
	bool CDisasmDocument::SetUserLabel( uint64_t _ui64Address, const CSecureWString &_swsName ) {
		try {
			if ( _swsName.empty() ) {
				m_mLabels.erase( KeyOf( _ui64Address ) );
			}
			else {
				if ( !ValidLabel( _swsName ) ) { return false; }
				uint64_t ui64Other = 0;
				if ( SymbolToAddress( _swsName, ui64Other ) && ui64Other != _ui64Address ) { return false; }
				m_mLabels[KeyOf( _ui64Address )] = _swsName;
			}
			BuildLines();
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the user's comment at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the comment, or an empty string.
	 **/
	CSecureWString CDisasmDocument::UserComment( uint64_t _ui64Address ) const {
		auto aIt = m_mComments.find( KeyOf( _ui64Address ) );
		return aIt == m_mComments.end() ? CSecureWString() : aIt->second;
	}

	/**
	 * Sets or removes (with empty text) the user's comment at an address.
	 *
	 * \param _ui64Address The address.
	 * \param _swsText The comment.
	 **/
	void CDisasmDocument::SetUserComment( uint64_t _ui64Address, const CSecureWString &_swsText ) {
		try {
			if ( _swsText.empty() ) { m_mComments.erase( KeyOf( _ui64Address ) ); }
			else { m_mComments[KeyOf( _ui64Address )] = _swsText; }
			++m_ui64Revision;
		}
		catch ( ... ) {}
	}

	/**
	 * Sets or removes (with CDisasmAnalysis::MX_O_NONE) an override at an address and analyzes again.
	 *
	 * \param _ui64Address The address.
	 * \param _ui8Override CDisasmAnalysis::MX_OVERRIDES.
	 **/
	void CDisasmDocument::SetOverride( uint64_t _ui64Address, uint8_t _ui8Override ) {
		try {
			if ( _ui8Override == CDisasmAnalysis::MX_O_NONE ) { m_mOverrides.erase( KeyOf( _ui64Address ) ); }
			else { m_mOverrides[KeyOf( _ui64Address )] = _ui8Override; }
		}
		catch ( ... ) {}
		Reanalyze();
	}

	/**
	 * Gets the override at an address.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the CDisasmAnalysis::MX_OVERRIDES value (MX_O_NONE if there is none).
	 **/
	uint8_t CDisasmDocument::Override( uint64_t _ui64Address ) const {
		auto aIt = m_mOverrides.find( KeyOf( _ui64Address ) );
		return aIt == m_mOverrides.end() ? uint8_t( CDisasmAnalysis::MX_O_NONE ) : aIt->second;
	}

	/**
	 * Makes sure an address is decoded as code (for example, the address the CPU is executing), without marking it as a
	 *	user override.  The space is analyzed again if the address was not code.
	 *
	 * \param _ui64Address The address.
	 * \param _bExecuted True if the address is known to be the start of an instruction the CPU executed (the instructions from it are
	 *	then decoded whatever they are), false if it is only a hint (such as a PC that may be in the middle of an instruction), which
	 *	is decoded only as far as ordinary instructions go.
	 * \return Returns true if the listing changed.
	 **/
	bool CDisasmDocument::EnsureCode( uint64_t _ui64Address, bool _bExecuted ) {
		if ( !m_bCode || !m_sSpaceInfo.Contains( _ui64Address ) ) { return false; }
		const uint8_t ui8Flags = m_daAnalysis.Flags( _ui64Address );
		if ( (ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_DATA)) || !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) ) { return false; }
		const MX_KEY kKey = KeyOf( _ui64Address );
		std::set<MX_KEY> & sSet = _bExecuted ? m_sKnownCode : m_sHintCode;
		if ( sSet.count( kKey ) || m_sKnownCode.count( kKey ) ) { return false; }
		try {
			if ( sSet.size() >= 4096 ) { sSet.erase( sSet.begin() ); }
			sSet.insert( kKey );
		}
		catch ( ... ) { return false; }
		Reanalyze();
		return true;
	}

	/**
	 * Finds where the program starts: the entry point the source gives, the reset vector, or the first entry point or function.
	 *
	 * \param _ui64Address Receives the address.
	 * \return Returns true if an address was found.
	 **/
	bool CDisasmDocument::EntryPoint( uint64_t &_ui64Address ) const {
		for ( const auto & sSym : m_vSourceSymbols ) {
			if ( sSym.ui8Kind == CDisasmSource::MX_SK_ENTRY && m_sSpaceInfo.Contains( sSym.ui64Address ) ) {
				_ui64Address = sSym.ui64Address;
				return true;
			}
		}
		for ( const auto & eEntry : m_daAnalysis.Entries() ) {
			if ( eEntry.ui8Kind == CDisasmAnalysis::MX_EK_RESET ) {
				_ui64Address = eEntry.ui64Address;
				return true;
			}
		}
		if ( !m_daAnalysis.Entries().empty() ) {
			_ui64Address = m_daAnalysis.Entries()[0].ui64Address;
			return true;
		}
		if ( !m_daAnalysis.Functions().empty() ) {
			_ui64Address = m_daAnalysis.Functions()[0].ui64Start;
			return true;
		}
		return false;
	}

	/**
	 * Gets the user's labels of the space being viewed (and its banks).
	 *
	 * \param _vLabels Receives the addresses and names.
	 **/
	void CDisasmDocument::UserLabels( std::vector<std::pair<uint64_t, CSecureWString>> &_vLabels ) const {
		_vLabels.clear();
		try {
			for ( const auto & lLabel : m_mLabels ) {
				if ( lLabel.first.ui32Space != m_sSpaceInfo.ui32Region ) { continue; }
				if ( KeyOf( lLabel.first.ui64Address ).ui32Bank != lLabel.first.ui32Bank ) { continue; }
				_vLabels.emplace_back( lLabel.first.ui64Address, lLabel.second );
			}
		}
		catch ( ... ) { _vLabels.clear(); }
	}

	/**
	 * Gets the name of a function.
	 *
	 * \param _ui32Function The index of the function.
	 * \return Returns the name.
	 **/
	CSecureWString CDisasmDocument::FunctionName( uint32_t _ui32Function ) const {
		if ( _ui32Function >= m_daAnalysis.Functions().size() ) { return CSecureWString(); }
		CSecureWString swsName;
		int64_t i64Off = 0;
		const uint64_t ui64Start = m_daAnalysis.Functions()[_ui32Function].ui64Start;
		if ( AddressToSymbol( ui64Start, swsName, i64Off ) && !i64Off ) { return swsName; }
		return AddressText( ui64Start, true );
	}

	/**
	 * Gets the name of an entry point.
	 *
	 * \param _ui8Kind The CDisasmAnalysis::MX_ENTRY_KINDS value.
	 * \return Returns the name.
	 **/
	CSecureWString CDisasmDocument::EntryName( uint8_t _ui8Kind ) const {
		return _ui8Kind < std::size( m_swsEntries ) ? m_swsEntries[_ui8Kind] : CSecureWString();
	}

	/**
	 * Gets the name the source gives an address (an export, an import, or the entry point).
	 *
	 * \param _ui64Address The address.
	 * \return Returns the name, or an empty string.
	 **/
	CSecureWString CDisasmDocument::SourceName( uint64_t _ui64Address ) const {
		auto aIt = m_mSourceNames.find( _ui64Address );
		return aIt == m_mSourceNames.end() ? CSecureWString() : aIt->second;
	}

	/**
	 * Gets the name of a kind of cross reference.
	 *
	 * \param _ui8Kind The CDisasmAnalysis::MX_XREF_KINDS value.
	 * \return Returns the name.
	 **/
	CSecureWString CDisasmDocument::XrefKindName( uint8_t _ui8Kind ) const {
		return _ui8Kind < m_vXrefKinds.size() ? m_vXrefKinds[_ui8Kind] : CSecureWString();
	}

	/**
	 * Gets the name of an address (a symbol) or its address as text.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmDocument::AddressName( uint64_t _ui64Address ) const {
		CSecureWString swsName;
		int64_t i64Off = 0;
		if ( AddressToSymbol( _ui64Address, swsName, i64Off ) ) {
			std::wstring wsRet = swsName;
			if ( i64Off ) {
				wsRet.push_back( L'+' );
				AppendHex( wsRet, uint64_t( i64Off ), 1 );
			}
			return wsRet;
		}
		return AddressText( _ui64Address, true );
	}

	/**
	 * Gets an address as hexadecimal text, padded to the width of the space.
	 *
	 * \param _ui64Address The address.
	 * \param _bMarked If true, the number is marked the way the instruction set marks hexadecimal numbers ($1234, 1234h).
	 * \return Returns the text.
	 **/
	std::wstring CDisasmDocument::AddressText( uint64_t _ui64Address, bool _bMarked ) const {
		std::wstring wsRet;
		if ( _bMarked ) { AppendNumber( wsRet, _ui64Address, AddressDigits() ); }
		else { AppendHex( wsRet, _ui64Address, AddressDigits() ); }
		return wsRet;
	}

	/**
	 * Gets the number of hexadecimal digits of addresses of the space being viewed.
	 *
	 * \return Returns 4, 6, 8, or 16.
	 **/
	uint32_t CDisasmDocument::AddressDigits() const {
		const uint64_t ui64Last = m_sSpaceInfo.Last();
		if ( ui64Last <= 0xFFFFULL ) { return 4; }
		if ( ui64Last <= 0xFFFFFFULL ) { return 6; }
		if ( ui64Last <= 0xFFFFFFFFULL ) { return 8; }
		return 16;
	}

	/**
	 * Converts text to an address: a symbol, or an expression of the expression evaluator in which numbers are hexadecimal ($1234,
	 *	0x1234, 1234h, and 1234 are all the same) and names are symbols and (when _pcCpu is given) registers, such as sub_8000+3,
	 *	PC-2, or u16[0xFFFC].
	 *
	 * \param _wsText The text.
	 * \param _ui64Address Receives the address.
	 * \param _pcCpu The registers to use for register names, or nullptr.
	 * \param _bAnySpace If true, the address can be outside the space being viewed (in another space of the source).
	 * \return Returns true if the text names an address of the space being viewed (or, with _bAnySpace, any address).
	 **/
	bool CDisasmDocument::ParseAddress( const std::wstring &_wsText, uint64_t &_ui64Address, const MX_CPU * _pcCpu, bool _bAnySpace ) const {
		try {
			size_t sStart = 0, sEnd = _wsText.size();
			while ( sStart < sEnd && std::iswspace( _wsText[sStart] ) ) { ++sStart; }
			while ( sEnd > sStart && std::iswspace( _wsText[sEnd-1] ) ) { --sEnd; }
			if ( sStart == sEnd ) { return false; }
			const std::wstring wsText = _wsText.substr( sStart, sEnd - sStart );
			uint64_t ui64Value = 0;
			if ( SymbolToAddress( CSecureWString( wsText ), ui64Value ) && (_bAnySpace || m_sSpaceInfo.Contains( ui64Value )) ) {
				_ui64Address = ui64Value;
				return true;
			}
			std::wstring wsExp;
			bool bQuoted = false;
			wchar_t wcQuote = 0;
			for ( size_t I = 0; I < wsText.size(); ++I ) {
				const wchar_t wcC = wsText[I];
				if ( bQuoted ) {
					wsExp.push_back( wcC );
					if ( wcC == L'\\' && I + 1 < wsText.size() ) { wsExp.push_back( wsText[++I] ); }
					else if ( wcC == wcQuote ) { bQuoted = false; }
					continue;
				}
				if ( wcC == L'"' || wcC == L'\'' ) {
					bQuoted = true;
					wcQuote = wcC;
					wsExp.push_back( wcC );
					continue;
				}
				if ( wcC == L'$' && I + 1 < wsText.size() && std::iswxdigit( wsText[I+1] ) ) {
					wsExp.push_back( L'0' );
					wsExp.push_back( L'x' );
					continue;
				}
				wsExp.push_back( wcC );
			}
			const CDocIdentifiers diIds( (*this), _pcCpu );
			if ( !CDisasmExpression::Evaluate( WideToUtf8( wsExp ), &diIds, true, ui64Value ) ) { return false; }
			if ( !_bAnySpace && !m_sSpaceInfo.Contains( ui64Value ) ) { return false; }
			_ui64Address = ui64Value;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Finds the space that holds an address, preferring the space being viewed and then spaces that hold code.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the index of the space, or SIZE_MAX.
	 **/
	size_t CDisasmDocument::SpaceOf( uint64_t _ui64Address ) const {
		if ( !m_upSource ) { return SIZE_MAX; }
		if ( m_sSpaceInfo.Contains( _ui64Address ) ) { return m_sSpace; }
		size_t sAny = SIZE_MAX;
		try {
			CDisasmSource::MX_SPACE sSpace;
			for ( size_t I = 0; I < m_upSource->Spaces(); ++I ) {
				if ( !m_upSource->Space( I, sSpace ) || !sSpace.Contains( _ui64Address ) ) { continue; }
				if ( sSpace.ui32Flags & CDisasmSource::MX_SF_CODE ) { return I; }
				if ( sAny == SIZE_MAX ) { sAny = I; }
			}
		}
		catch ( ... ) {}
		return sAny;
	}

	/**
	 * Gets the value of a name used in an expression: a register of the CPU (any register of CDisasmArch::Registers(), in any case,
	 *	when _pcCpu is given and holds it) or a symbol of the space being viewed.
	 *
	 * \param _sName The name (UTF-8).
	 * \param _pcCpu The registers, or nullptr.
	 * \param _ui64Value Receives the value.
	 * \return Returns true if the name is known.
	 **/
	bool CDisasmDocument::ResolveIdentifier( const std::string &_sName, const MX_CPU * _pcCpu, uint64_t &_ui64Value ) const {
		if ( _sName.empty() ) { return false; }
		try {
			if ( _pcCpu && m_upArch && _sName.size() <= 16 ) {
				std::wstring wsUpper;
				for ( char cC : _sName ) { wsUpper.push_back( wchar_t( (cC >= 'a' && cC <= 'z') ? (cC - 'a' + 'A') : cC ) ); }
				const std::vector<CDisasmArch::MX_REGISTER> & vRegs = m_upArch->Registers();
				for ( uint32_t I = 0; I < (*_pcCpu).ui32Count && I < vRegs.size() && I < MX_DL_CPU_REGISTERS; ++I ) {
					if ( !(*_pcCpu).bValid[I] ) { continue; }
					if ( vRegs[I].swsName == wsUpper || (!vRegs[I].swsAlias.empty() && vRegs[I].swsAlias == wsUpper) ) {
						_ui64Value = (*_pcCpu).ui64Values[I];
						return true;
					}
				}
			}
			const std::wstring wsName = Utf8ToWide( _sName );
			if ( wsName.empty() ) { return false; }
			return SymbolToAddress( CSecureWString( wsName ), _ui64Value );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Reads bytes of the space being viewed (from the snapshot that was analyzed).
	 *
	 * \param _ui64Address The address of the first byte.
	 * \param _pvDst Receives the bytes.
	 * \param _sSize The number of bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CDisasmDocument::ReadMemory( uint64_t _ui64Address, void * _pvDst, size_t _sSize ) const {
		if ( !_pvDst || !_sSize ) { return false; }
		return m_daAnalysis.Read( _ui64Address, static_cast<uint8_t *>(_pvDst), _sSize ) == _sSize;
	}

	/**
	 * Reads the registers of the CPU of the space being viewed.
	 *
	 * \param _cCpu Receives the registers.
	 * \return Returns true if any register was read.
	 **/
	bool CDisasmDocument::ReadCpu( MX_CPU &_cCpu ) const {
		_cCpu = MX_CPU();
		if ( !m_upSource || !m_bCode || !m_upArch ) { return false; }
		uint32_t ui32Proc = UINT32_MAX;
		for ( uint32_t I = 0; I < m_upSource->Processors(); ++I ) {
			if ( m_upSource->ProcessorSpace( I ) == m_sSpace ) {
				ui32Proc = I;
				break;
			}
		}
		if ( ui32Proc == UINT32_MAX ) { return false; }
		bool bAny = false;
		const std::vector<CDisasmArch::MX_REGISTER> & vRegs = m_upArch->Registers();
		_cCpu.ui32Count = uint32_t( std::min<size_t>( vRegs.size(), MX_DL_CPU_REGISTERS ) );
		_cCpu.ui32Pc = m_upArch->RegisterWithRole( CDisasmArch::MX_RR_PROGRAM_COUNTER );
		for ( uint32_t I = 0; I < _cCpu.ui32Count; ++I ) {
			char szName[16] = {};
			for ( size_t J = 0; J < vRegs[I].swsName.size() && J < 15; ++J ) { szName[J] = char( vRegs[I].swsName[J] ); }
			_cCpu.bValid[I] = m_upSource->ReadRegister( ui32Proc, szName, _cCpu.ui64Values[I] );
			bAny = bAny || _cCpu.bValid[I];
		}
		_cCpu.bInstruction = m_upSource->QueryInstruction( ui32Proc, _cCpu.iInstruction );
		return bAny || _cCpu.bInstruction;
	}

	/**
	 * Gets the name of an address (implements CDisasmSymbols).
	 *
	 * \param _ui64Address The address.
	 * \param _swsName Receives the name.
	 * \param _i64Offset Receives the offset from the named address.
	 * \return Returns true if the address has a name.
	 **/
	bool CDisasmDocument::AddressToSymbol( uint64_t _ui64Address, CSecureWString &_swsName, int64_t &_i64Offset ) const {
		_i64Offset = 0;
		try {
			auto aIt = m_mLabels.find( KeyOf( _ui64Address ) );
			if ( aIt != m_mLabels.end() ) {
				_swsName = aIt->second;
				return true;
			}
			auto aSrc = m_mSourceNames.find( _ui64Address );
			if ( aSrc != m_mSourceNames.end() ) {
				_swsName = aSrc->second;
				return true;
			}
			if ( AutoName( _ui64Address, _swsName ) ) { return true; }
			if ( m_bHardware && (m_ui32Options & MX_O_HARDWARE_NAMES) ) {
				const CSecureWString * pswsHw = HardwareName( _ui64Address );
				if ( pswsHw ) {
					_swsName = (*pswsHw);
					return true;
				}
			}
			if ( _ui64Address ) {
				const uint64_t ui64Prev = _ui64Address - 1;
				aIt = m_mLabels.find( KeyOf( ui64Prev ) );
				const uint8_t ui8Flags = m_daAnalysis.Flags( ui64Prev );
				if ( aIt != m_mLabels.end() && !(ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE)) ) {
					_swsName = aIt->second;
					_i64Offset = 1;
					return true;
				}
			}
		}
		catch ( ... ) {}
		_swsName.clear();
		return false;
	}

	/**
	 * Gets the user's comment at an address (implements CDisasmSymbols).
	 *
	 * \param _ui64Address The address.
	 * \param _swsComment Receives the comment.
	 * \return Returns true if there is a comment.
	 **/
	bool CDisasmDocument::AddressComment( uint64_t _ui64Address, CSecureWString &_swsComment ) const {
		_swsComment = UserComment( _ui64Address );
		return !_swsComment.empty();
	}

	/**
	 * Gets the address of a name (implements CDisasmSymbols).
	 *
	 * \param _swsName The name.
	 * \param _ui64Address Receives the address.
	 * \return Returns true if the name is known.
	 **/
	bool CDisasmDocument::SymbolToAddress( const CSecureWString &_swsName, uint64_t &_ui64Address ) const {
		if ( _swsName.empty() ) { return false; }
		try {
			for ( const auto & lLabel : m_mLabels ) {
				if ( lLabel.first.ui32Space != m_sSpaceInfo.ui32Region || lLabel.second != _swsName ) { continue; }
				if ( KeyOf( lLabel.first.ui64Address ).ui32Bank != lLabel.first.ui32Bank ) { continue; }
				_ui64Address = lLabel.first.ui64Address;
				return true;
			}
			auto aSrc = m_mSourceAddresses.find( _swsName );
			if ( aSrc != m_mSourceAddresses.end() && UserLabel( aSrc->second ).empty() ) {
				_ui64Address = aSrc->second;
				return true;
			}
			for ( const auto & eEntry : m_daAnalysis.Entries() ) {
				if ( EntryName( eEntry.ui8Kind ) == _swsName && UserLabel( eEntry.ui64Address ).empty() ) {
					_ui64Address = eEntry.ui64Address;
					return true;
				}
			}
			for ( const auto & swsPrefix : m_swsPrefixes ) {
				if ( _swsName.size() > swsPrefix.size() && _swsName.compare( 0, swsPrefix.size(), swsPrefix ) == 0 ) {
					uint64_t ui64Value = 0;
					size_t I = swsPrefix.size();
					for ( ; I < _swsName.size(); ++I ) {
						const wchar_t wcC = _swsName[I];
						uint32_t ui32D;
						if ( wcC >= L'0' && wcC <= L'9' ) { ui32D = uint32_t( wcC - L'0' ); }
						else if ( wcC >= L'A' && wcC <= L'F' ) { ui32D = uint32_t( wcC - L'A' + 10 ); }
						else if ( wcC >= L'a' && wcC <= L'f' ) { ui32D = uint32_t( wcC - L'a' + 10 ); }
						else { break; }
						ui64Value = (ui64Value << 4) | ui32D;
					}
					CSecureWString swsCheck;
					if ( I == _swsName.size() && AutoName( ui64Value, swsCheck ) && swsCheck == _swsName ) {
						_ui64Address = ui64Value;
						return true;
					}
				}
			}
			if ( m_bHardware ) {
				for ( size_t I = 0; I < m_vHardware.size(); ++I ) {
					if ( m_vHardware[I].empty() || m_vHardware[I] != _swsName ) { continue; }
					_ui64Address = I < 8 ? (0x2000 + I) : (0x4000 + (I - 8));
					return true;
				}
			}
		}
		catch ( ... ) {}
		return false;
	}

	/**
	 * Appends hexadecimal digits.
	 *
	 * \param _wsDst The text to which to append.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 **/
	void CDisasmDocument::AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) {
		wchar_t wcBuf[17];
		uint32_t ui32Len = 0;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wcBuf[ui32Len++] = wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) );
			_ui64Value >>= 4;
		} while ( _ui64Value && ui32Len < 16 );
		for ( uint32_t I = ui32Len; I < _ui32Digits && I < 16; ++I ) { _wsDst.push_back( L'0' ); }
		while ( ui32Len ) { _wsDst.push_back( wcBuf[--ui32Len] ); }
	}

	/**
	 * Determines whether text is a valid label (a letter, _, ., or @ followed by letters, digits, _, ., or @).
	 *
	 * \param _wsName The text.
	 * \return Returns true if the text is a valid label.
	 **/
	bool CDisasmDocument::ValidLabel( const std::wstring &_wsName ) {
		if ( _wsName.empty() || _wsName.size() > 256 ) { return false; }
		for ( size_t I = 0; I < _wsName.size(); ++I ) {
			const wchar_t wcC = _wsName[I];
			const bool bAlpha = (wcC >= L'a' && wcC <= L'z') || (wcC >= L'A' && wcC <= L'Z') || wcC == L'_' || wcC == L'.' || wcC == L'@' || wcC > 0x7F;
			const bool bDigit = wcC >= L'0' && wcC <= L'9';
			if ( !bAlpha && !(I && bDigit) ) { return false; }
		}
		return true;
	}

	/**
	 * Builds the lines of the listing.
	 **/
	void CDisasmDocument::BuildLines() {
		++m_ui64Revision;
		m_vLines.clear();
		try {
			const uint64_t ui64Base = m_daAnalysis.Base();
			const uint64_t ui64End = ui64Base + m_daAnalysis.Size();
			const uint64_t ui64PerLine = m_bCode ? 8 : 16;
			uint64_t ui64Addr = ui64Base;
			const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = nullptr;
			auto fReadable = [&]( uint64_t _ui64Address, uint64_t _ui64Size ) {
				for ( uint64_t I = 0; I < _ui64Size; ++I ) {
					if ( !(m_daAnalysis.Flags( _ui64Address + I ) & CDisasmAnalysis::MX_F_READABLE) ) { return false; }
				}
				return true;
			};
			while ( ui64Addr < ui64End && ui64Addr >= ui64Base ) {
				const uint8_t ui8Flags = m_daAnalysis.Flags( ui64Addr );
				MX_LINE lLine;
				lLine.ui64Address = ui64Addr;
				if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) ) {
					lLine.ui8Kind = MX_LK_GAP;
					lLine.ui64Size = std::max<uint64_t>( m_daAnalysis.UnreadableRun( ui64Addr ), 1 );
					m_vLines.push_back( lLine );
					ui64Addr += lLine.ui64Size;
					continue;
				}
				if ( (ui8Flags & CDisasmAnalysis::MX_F_FUNCTION) && !m_vLines.empty() ) {
					MX_LINE lSep;
					lSep.ui64Address = ui64Addr;
					lSep.ui64Size = 0;
					lSep.ui8Kind = MX_LK_SEPARATOR;
					m_vLines.push_back( lSep );
				}
				CSecureWString swsName;
				int64_t i64Off = 0;
				if ( (ui8Flags & (CDisasmAnalysis::MX_F_LABEL | CDisasmAnalysis::MX_F_FUNCTION | CDisasmAnalysis::MX_F_ENTRY)) || m_mLabels.count( KeyOf( ui64Addr ) ) ) {
					if ( AddressToSymbol( ui64Addr, swsName, i64Off ) && !i64Off ) {
						MX_LINE lLabel;
						lLabel.ui64Address = ui64Addr;
						lLabel.ui64Size = 0;
						lLabel.ui8Kind = MX_LK_LABEL;
						m_vLines.push_back( lLabel );
					}
				}
				if ( (ui8Flags & CDisasmAnalysis::MX_F_CODE_START) && m_upArch ) {
					MX_DIS_INSTRUCTION diInstr;
					m_daAnalysis.Decode( m_upArch->Decoder(), ui64Addr, MX_DDL_LENGTH, diInstr );
					lLine.ui8Kind = MX_LK_CODE;
					lLine.ui64Size = std::max<uint64_t>( diInstr.ui8Size, 1 );
				}
				else if ( (ui8Flags & CDisasmAnalysis::MX_F_POINTER) && fReadable( ui64Addr, m_daAnalysis.PointerBytes() ) ) {
					lLine.ui8Kind = MX_LK_POINTER;
					lLine.ui64Size = m_daAnalysis.PointerBytes();
				}
				else if ( (pjtTable = m_daAnalysis.TableAt( ui64Addr )) != nullptr && (ui64Addr - pjtTable->ui64Table) % pjtTable->ui8EntryBytes == 0 &&
					fReadable( ui64Addr, pjtTable->ui8EntryBytes ) ) {
					lLine.ui8Kind = MX_LK_TABLE;
					lLine.ui64Size = pjtTable->ui8EntryBytes;
				}
				else {
					lLine.ui8Kind = MX_LK_DATA;
					uint64_t ui64Run = 1;
					uint8_t ui8First = 0, ui8Next = 0;
					ReadByte( ui64Addr, ui8First );
					while ( ui64Addr + ui64Run < ui64End && !BreaksData( ui64Addr + ui64Run ) && ReadByte( ui64Addr + ui64Run, ui8Next ) && ui8Next == ui8First ) { ++ui64Run; }
					if ( ui64Run >= ui64PerLine * 4 ) {
						lLine.ui8Kind = MX_LK_FILL;
						lLine.ui64Size = ui64Run;
						m_vLines.push_back( lLine );
						ui64Addr += ui64Run;
						continue;
					}
					uint64_t ui64Size = 1;
					while ( ui64Size < ui64PerLine && ui64Addr + ui64Size < ui64End && !BreaksData( ui64Addr + ui64Size ) ) { ++ui64Size; }
					if ( !m_bCode ) {
						const uint64_t ui64Align = ui64PerLine - ((ui64Addr - ui64Base) % ui64PerLine);
						ui64Size = std::min( ui64Size, ui64Align );
					}
					lLine.ui64Size = ui64Size;
				}
				m_vLines.push_back( lLine );
				ui64Addr += lLine.ui64Size;
			}
		}
		catch ( ... ) { m_vLines.clear(); }
	}

	/**
	 * Reads the space being viewed.
	 *
	 * \param _vBytes Receives the bytes.
	 * \param _vReadable Receives the readability of each byte.
	 **/
	void CDisasmDocument::Snapshot( std::vector<uint8_t> &_vBytes, std::vector<uint8_t> &_vReadable ) const {
		_vBytes.clear();
		_vReadable.clear();
		if ( !m_upSource || !m_sSpaceInfo.ui64Size ) { return; }
		try {
			const size_t sSize = size_t( std::min<uint64_t>( m_sSpaceInfo.ui64Size, CDisasmAnalysis::MX_AV_MAX_SIZE ) );
			_vBytes.assign( sSize, 0 );
			_vReadable.assign( sSize, 0 );
			size_t sPos = 0;
			while ( sPos < sSize ) {
				const size_t sChunk = std::min<size_t>( sSize - sPos, 0x4000 );
				const size_t sGot = std::min( m_upSource->Read( m_sSpace, m_sSpaceInfo.ui64First + sPos, &_vBytes[sPos], sChunk ), sChunk );
				for ( size_t I = 0; I < sGot; ++I ) { _vReadable[sPos+I] = 1; }
				if ( sGot == sChunk ) {
					sPos += sChunk;
					continue;
				}
				sPos += sGot;
				const size_t sSkip = 0x100 - (sPos & 0xFF);
				sPos += sSkip;
			}
		}
		catch ( ... ) {
			_vBytes.clear();
			_vReadable.clear();
		}
	}

	/**
	 * Analyzes a snapshot of the space being viewed.
	 *
	 * \param _vBytes The bytes.
	 * \param _vReadable The readability of each byte.
	 **/
	void CDisasmDocument::Analyze( std::vector<uint8_t> &&_vBytes, std::vector<uint8_t> &&_vReadable ) {
		try {
			CDisasmAnalysis::MX_INPUT iInput;
			iInput.ui64Base = m_sSpaceInfo.ui64First;
			iInput.vBytes = std::move( _vBytes );
			iInput.vReadable = std::move( _vReadable );
			iInput.ui8PointerBytes = uint8_t( m_upArch ? m_upArch->PointerBytes() : 2 );
			if ( m_bCode ) {
				iInput.ui32Accept = (m_ui32Options & MX_O_UNDOCUMENTED) ? uint32_t( MX_DAC_ALL ) : uint32_t( MX_DAC_ALL & ~(MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE) );
				iInput.ui64TrustFirst = m_sSpaceInfo.ui64TrustFirst;
				iInput.ui64TrustEnd = std::max( m_sSpaceInfo.ui64TrustEnd, m_sSpaceInfo.ui64TrustFirst );
				m_ui64DataNamesFirst = (m_sSpaceInfo.ui32Flags & CDisasmSource::MX_SF_CPU_BUS) ? m_sSpaceInfo.ui64TrustFirst : 0;
				if ( m_sSpaceInfo.ui32Flags & CDisasmSource::MX_SF_CPU_BUS ) {
					std::vector<CDisasmArch::MX_VECTOR> vVectors;
					m_upArch->Vectors( vVectors );
					const size_t sPtr = iInput.ui8PointerBytes;
					for ( const auto & vVec : vVectors ) {
						if ( !m_sSpaceInfo.Contains( vVec.ui64Address ) || !m_sSpaceInfo.Contains( vVec.ui64Address + (sPtr - 1) ) ) { continue; }
						const size_t sOff = size_t( vVec.ui64Address - iInput.ui64Base );
						if ( sOff + sPtr > iInput.vBytes.size() ) { continue; }
						bool bReadable = true;
						uint64_t ui64Target = 0;
						for ( size_t J = sPtr; J--; ) {
							bReadable = bReadable && iInput.vReadable[sOff+J];
							ui64Target = (ui64Target << 8) | iInput.vBytes[sOff+J];
						}
						if ( !bReadable ) { continue; }
						CDisasmAnalysis::MX_ENTRY eEntry;
						eEntry.ui64Vector = vVec.ui64Address;
						eEntry.ui64Address = ui64Target;
						eEntry.ui8Kind = vVec.ui8Kind;
						iInput.vEntries.push_back( eEntry );
					}
				}
				iInput.pHelper = m_upArch->AnalysisHelper();
				for ( const auto & sSym : m_vSourceSymbols ) {
					if ( NoReturnName( sSym.swsName ) ) { iInput.vNoReturn.push_back( sSym.ui64Address ); }
				}
				for ( const auto & sSym : m_vSourceSymbols ) {
					if ( !m_sSpaceInfo.Contains( sSym.ui64Address ) ) { continue; }
					if ( sSym.ui8Kind == CDisasmSource::MX_SK_FUNCTION || sSym.ui8Kind == CDisasmSource::MX_SK_ENTRY ) {
						CDisasmAnalysis::MX_ENTRY eEntry;
						eEntry.ui64Address = sSym.ui64Address;
						eEntry.ui8Kind = CDisasmAnalysis::MX_EK_OTHER;
						iInput.vEntries.push_back( eEntry );
					}
					else if ( sSym.ui8Kind == CDisasmSource::MX_SK_IMPORT ) {
						iInput.vPointers.push_back( sSym.ui64Address );
					}
				}
				for ( const auto & kHint : m_sHintCode ) {
					if ( !m_sSpaceInfo.Contains( kHint.ui64Address ) || KeyOf( kHint.ui64Address ).ui32Bank != kHint.ui32Bank ) { continue; }
					iInput.mOverrides[kHint.ui64Address] = CDisasmAnalysis::MX_O_CODE;
				}
				for ( const auto & kKnown : m_sKnownCode ) {
					if ( !m_sSpaceInfo.Contains( kKnown.ui64Address ) || KeyOf( kKnown.ui64Address ).ui32Bank != kKnown.ui32Bank ) { continue; }
					iInput.vExecuted.push_back( kKnown.ui64Address );
				}
				for ( const auto & oOver : m_mOverrides ) {
					if ( oOver.first.ui32Space != m_sSpaceInfo.ui32Region ) { continue; }
					if ( KeyOf( oOver.first.ui64Address ).ui32Bank != oOver.first.ui32Bank ) { continue; }
					iInput.mOverrides[oOver.first.ui64Address] = oOver.second;
				}
			}
			if ( m_upArch ) { m_daAnalysis.Analyze( m_upArch->Decoder(), std::move( iInput ) ); }
			else { m_daAnalysis.Clear(); }
		}
		catch ( ... ) {
			m_daAnalysis.Clear();
		}
		BuildLines();
	}

	/**
	 * Gets the automatic name of an address.
	 *
	 * \param _ui64Address The address.
	 * \param _swsName Receives the name.
	 * \return Returns true if the address has an automatic name.
	 **/
	bool CDisasmDocument::AutoName( uint64_t _ui64Address, CSecureWString &_swsName ) const {
		const uint8_t ui8Flags = m_daAnalysis.Flags( _ui64Address );
		if ( !(ui8Flags & (CDisasmAnalysis::MX_F_LABEL | CDisasmAnalysis::MX_F_FUNCTION | CDisasmAnalysis::MX_F_ENTRY)) ) { return false; }
		if ( ui8Flags & CDisasmAnalysis::MX_F_ENTRY ) {
			const uint8_t ui8Entry = m_daAnalysis.EntryAt( _ui64Address );
			if ( ui8Entry != CDisasmAnalysis::MX_EK_NONE ) {
				_swsName = EntryName( ui8Entry );
				return true;
			}
		}
		if ( ui8Flags & CDisasmAnalysis::MX_F_CODE ) { return false; }
		if ( m_bHardware && HardwareName( _ui64Address ) ) { return false; }
		if ( !(ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_FUNCTION)) ) {
			if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) || _ui64Address < m_ui64DataNamesFirst ) { return false; }
		}
		size_t sPrefix;
		const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = m_daAnalysis.TableAt( _ui64Address );
		if ( ui8Flags & CDisasmAnalysis::MX_F_FUNCTION ) { sPrefix = 0; }
		else if ( ui8Flags & CDisasmAnalysis::MX_F_CODE_START ) { sPrefix = 1; }
		else if ( pjtTable && pjtTable->ui64Table == _ui64Address ) { sPrefix = 6; }
		else {
			const uint32_t ui32Size = (ui8Flags & CDisasmAnalysis::MX_F_POINTER) ? m_daAnalysis.PointerBytes() : m_daAnalysis.AccessSize( _ui64Address );
			sPrefix = ui32Size >= 8 ? 5 : (ui32Size >= 4 ? 4 : (ui32Size >= 2 ? 3 : 2));
		}
		_swsName = m_swsPrefixes[sPrefix];
		std::wstring wsHex;
		AppendHex( wsHex, _ui64Address, std::min<uint32_t>( AddressDigits(), 8 ) );
		_swsName += wsHex;
		return true;
	}

	/**
	 * Gets the name of a hardware register.
	 *
	 * \param _ui64Address The address.
	 * \return Returns the name, or nullptr.
	 **/
	const CSecureWString * CDisasmDocument::HardwareName( uint64_t _ui64Address ) const {
		size_t sIdx;
		if ( _ui64Address >= 0x2000 && _ui64Address <= 0x2007 ) { sIdx = size_t( _ui64Address - 0x2000 ); }
		else if ( _ui64Address >= 0x4000 && _ui64Address <= 0x4017 ) { sIdx = size_t( _ui64Address - 0x4000 ) + 8; }
		else { return nullptr; }
		if ( sIdx >= m_vHardware.size() || m_vHardware[sIdx].empty() ) { return nullptr; }
		return &m_vHardware[sIdx];
	}

	/**
	 * Determines whether a line break is needed before an address in a run of data.
	 *
	 * \param _ui64Address The address.
	 * \return Returns true if the address starts a new line.
	 **/
	bool CDisasmDocument::BreaksData( uint64_t _ui64Address ) const {
		const uint8_t ui8Flags = m_daAnalysis.Flags( _ui64Address );
		if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) ) { return true; }
		if ( ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_POINTER | CDisasmAnalysis::MX_F_FUNCTION | CDisasmAnalysis::MX_F_ENTRY) ) { return true; }
		if ( m_daAnalysis.TableAt( _ui64Address ) ) { return true; }
		if ( !m_mSourceNames.empty() && m_mSourceNames.count( _ui64Address ) ) { return true; }
		if ( m_bCode && (ui8Flags & CDisasmAnalysis::MX_F_LABEL) ) {
			CSecureWString swsName;
			int64_t i64Off = 0;
			if ( AddressToSymbol( _ui64Address, swsName, i64Off ) && !i64Off ) { return true; }
		}
		if ( !m_mLabels.empty() && m_mLabels.count( KeyOf( _ui64Address ) ) ) { return true; }
		if ( !m_mComments.empty() && m_mComments.count( KeyOf( _ui64Address ) ) ) { return true; }
		return false;
	}

	/**
	 * Gets the bytes of a range as hexadecimal text.
	 *
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmDocument::BytesText( uint64_t _ui64Address, size_t _sSize ) const {
		std::wstring wsRet;
		for ( size_t I = 0; I < _sSize; ++I ) {
			uint8_t ui8V = 0;
			if ( I ) { wsRet.push_back( L' ' ); }
			if ( ReadByte( _ui64Address + I, ui8V ) ) { AppendHex( wsRet, ui8V, 2 ); }
			else {
				wsRet.push_back( L'?' );
				wsRet.push_back( L'?' );
			}
		}
		return wsRet;
	}

	/**
	 * Reads a byte of the space being viewed (from the snapshot).
	 *
	 * \param _ui64Address The address.
	 * \param _ui8Value Receives the byte.
	 * \return Returns true if the byte could be read.
	 **/
	bool CDisasmDocument::ReadByte( uint64_t _ui64Address, uint8_t &_ui8Value ) const {
		_ui8Value = 0;
		return m_daAnalysis.Read( _ui64Address, &_ui8Value, 1 ) == 1;
	}

	/**
	 * Reads the names the source knows in the space being viewed.
	 **/
	void CDisasmDocument::LoadSourceSymbols() {
		m_mSourceNames.clear();
		m_mSourceAddresses.clear();
		m_vSourceSymbols.clear();
		if ( !m_upSource ) { return; }
		try {
			m_upSource->Symbols( m_sSpace, m_vSourceSymbols );
			for ( const auto & sSym : m_vSourceSymbols ) {
				if ( sSym.swsName.empty() ) { continue; }
				if ( sSym.ui8Kind != CDisasmSource::MX_SK_EXTERNAL && !m_sSpaceInfo.Contains( sSym.ui64Address ) ) { continue; }
				if ( !m_mSourceNames.count( sSym.ui64Address ) ) { m_mSourceNames[sSym.ui64Address] = sSym.swsName; }
				if ( !m_mSourceAddresses.count( sSym.swsName ) ) { m_mSourceAddresses[sSym.swsName] = sSym.ui64Address; }
			}
		}
		catch ( ... ) {
			m_mSourceNames.clear();
			m_mSourceAddresses.clear();
			m_vSourceSymbols.clear();
		}
	}

	/**
	 * Applies the case options to the formatting options.
	 **/
	void CDisasmDocument::ApplyCaseOptions() {
		const uint8_t ui8Case = (m_ui32Options & MX_O_LOWERCASE) ? uint8_t( MX_DCA_LOWER ) : uint8_t( MX_DCA_UPPER );
		m_dfoOptions.ui8MnemonicCase = ui8Case;
		m_dfoOptions.ui8RegisterCase = ui8Case;
		m_dfoOptions.ui8KeywordCase = ui8Case;
	}

	/**
	 * Appends a byte written the way the instruction set writes numbers.
	 *
	 * \param _wsDst The text to which to append.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 **/
	void CDisasmDocument::AppendNumber( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) const {
		if ( m_upArch ) { m_upArch->AppendNumber( _wsDst, _ui64Value, _ui32Digits ); }
		else { AppendHex( _wsDst, _ui64Value, _ui32Digits ); }
	}

	/**
	 * Determines whether a symbol names a function that never returns (ExitProcess, exit, abort, __stack_chk_fail, ...).  Module
	 *	names (KERNEL32.), import prefixes (__imp_), leading underscores, and stdcall decorations (@4) are ignored.
	 *
	 * \param _swsName The name.
	 * \return Returns true if the function never returns.
	 **/
	bool CDisasmDocument::NoReturnName( const CSecureWString &_swsName ) const {
		if ( _swsName.empty() || m_vNoReturnMangled.size() < 5 ) { return false; }
		std::wstring wsName( _swsName.c_str() );
		const std::wstring wsImp( m_vNoReturnMangled[0].c_str() );
		if ( wsName.compare( 0, wsImp.size(), wsImp ) == 0 ) { wsName.erase( 0, wsImp.size() ); }
		if ( !wsName.empty() && wsName[0] == L'?' ) {
			const std::wstring wsX( m_vNoReturnMangled[1].c_str() ), wsStd( m_vNoReturnMangled[2].c_str() );
			const std::wstring wsTerm( m_vNoReturnMangled[3].c_str() ), wsUnexp( m_vNoReturnMangled[4].c_str() );
			if ( wsName.compare( 0, wsX.size(), wsX ) == 0 && wsName.find( wsStd ) != std::wstring::npos ) { return true; }
			return wsName.compare( 0, wsTerm.size(), wsTerm ) == 0 || wsName.compare( 0, wsUnexp.size(), wsUnexp ) == 0;
		}
		const size_t sDot = wsName.rfind( L'.' );
		if ( sDot != std::wstring::npos && sDot + 1 < wsName.size() ) { wsName.erase( 0, sDot + 1 ); }
		if ( wsName.compare( 0, wsImp.size(), wsImp ) == 0 ) { wsName.erase( 0, wsImp.size() ); }
		const size_t sAt = wsName.rfind( L'@' );
		if ( sAt != std::wstring::npos && sAt + 1 < wsName.size() ) {
			bool bDigits = true;
			for ( size_t I = sAt + 1; I < wsName.size(); ++I ) { bDigits = bDigits && std::iswdigit( wsName[I] ); }
			if ( bDigits ) { wsName.erase( sAt ); }
		}
		size_t sLead = 0;
		while ( sLead < wsName.size() && wsName[sLead] == L'_' ) { ++sLead; }
		wsName.erase( 0, sLead );
		if ( wsName.empty() ) { return false; }
		for ( const auto & swsN : m_vNoReturnNames ) {
			if ( wsName == swsN.c_str() ) { return true; }
		}
		return false;
	}

	/**
	 * Splits a string at | characters.
	 *
	 * \param _swsText The text.
	 * \param _vParts Receives the parts ("-" becomes an empty part).
	 **/
	void CDisasmDocument::Split( const CSecureWString &_swsText, std::vector<CSecureWString> &_vParts ) {
		_vParts.clear();
		CSecureWString swsCur;
		for ( size_t I = 0; I <= _swsText.size(); ++I ) {
			if ( I == _swsText.size() || _swsText[I] == L'|' ) {
				if ( swsCur.size() == 1 && swsCur[0] == L'-' ) { swsCur.clear(); }
				_vParts.push_back( swsCur );
				swsCur.clear();
			}
			else { swsCur.push_back( _swsText[I] ); }
		}
	}

}	// namespace mx
