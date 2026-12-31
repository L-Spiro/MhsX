#include "MXDisasmDocument.h"
#include "../Strings/MXStringDecoder.h"
#include "MXDisasmExpression.h"
#include "MXDisasmFormatterBase.h"
#include "MXDisasmPeSource.h"
#include "MXLsCodeInterpreter.h"

#include <algorithm>
#include <cstring>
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

		/**
		 * Class CDocFlowContext
		 * \brief Gives the data flow of one function of a document what it needs.
		 **/
		class CDocFlowContext : public CDisasmDataFlow::CContext {
		public :
			CDocFlowContext( const CDisasmDocument &_ddDoc, uint32_t _ui32Function ) :
				m_ddDoc( _ddDoc ),
				m_ui32Function( _ui32Function ) {
			}


			// == Functions.
			/**
			 * Translates an instruction into LS-code.
			 *
			 * \param _ui64Address The address.
			 * \param _tTranslation Receives the translation.
			 * \return Returns true if the instruction was translated.
			 **/
			virtual bool													Lift( uint64_t _ui64Address, CLsCode::MX_TRANSLATION &_tTranslation ) const override { return m_ddDoc.Lift( _ui64Address, _tTranslation ); }

			/**
			 * Determines whether an address is an instruction of the function.
			 *
			 * \param _ui64Address The address.
			 * \return Returns true if the address starts an instruction of the function.
			 **/
			virtual bool													Member( uint64_t _ui64Address ) const override {
				const CDisasmAnalysis & daAnalysis = m_ddDoc.Analysis();
				return (daAnalysis.Flags( _ui64Address ) & CDisasmAnalysis::MX_F_CODE_START) && daAnalysis.FunctionAt( _ui64Address ) == m_ui32Function;
			}

			/**
			 * Reads memory that does not change.
			 *
			 * \param _ui64Address The address.
			 * \param _ui32Size The size, in bytes.
			 * \param _bBank The mapper.
			 * \param _ui64Value Receives the little-endian value.
			 * \return Returns true if the memory is constant and was read.
			 **/
			virtual bool													ReadConstant( uint64_t _ui64Address, uint32_t _ui32Size, const CDisasmDataFlow::MX_BANK &_bBank, uint64_t &_ui64Value ) const override {
				return m_ddDoc.ReadConstant( _ui64Address, _ui32Size, _bBank, _ui64Value );
			}

			/**
			 * Applies a write to a register of the mapper.
			 *
			 * \param _ui64Address The address written.
			 * \param _vValue The value written.
			 * \param _bBank The mapper, updated.
			 * \return Returns true if the address belongs to the mapper.
			 **/
			virtual bool													MapperWrite( uint64_t _ui64Address, const CDisasmDataFlow::MX_VALUE &_vValue, CDisasmDataFlow::MX_BANK &_bBank ) const override {
				if ( !m_ddDoc.TracksBanks() || !m_ddDoc.Source() ) { return false; }
				return m_ddDoc.Source()->MapperWrite( m_ddDoc.SpaceIndex(), _ui64Address, uint8_t( _vValue.ui64Value ), _vValue.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT,
					_bBank.ui64State, _bBank.bKnown );
			}

			/**
			 * Applies the effect of a call on the mapper.
			 *
			 * \param _ui64Callee The function called.
			 * \param _vRegisters The registers at the call.
			 * \param _bBank The mapper, updated.
			 * \return Returns true if the effect is known.
			 **/
			virtual bool													CallMapper( uint64_t _ui64Callee, const std::vector<CDisasmDataFlow::MX_VALUE> &_vRegisters, CDisasmDataFlow::MX_BANK &_bBank ) const override {
				return m_ddDoc.CallBankEffect( _ui64Callee, _vRegisters, _bBank );
			}

			/**
			 * Gets the bytes of arguments a function removes from the stack when it returns.
			 *
			 * \param _ui64Callee The function.
			 * \param _ui32Purge Receives the bytes.
			 * \return Returns true if the function is known.
			 **/
			virtual bool													Purge( uint64_t _ui64Callee, uint32_t &_ui32Purge ) const override { return m_ddDoc.FunctionPurge( _ui64Callee, _ui32Purge ); }

			/**
			 * Determines whether the caller removes the arguments of a function of unknown cleanup (it adds to the stack pointer right
			 *	after the call).
			 *
			 * \param _ui64Next The instruction after the call.
			 * \return Returns true if the caller removes the arguments.
			 **/
			virtual bool													CallerCleans( uint64_t _ui64Next ) const override {
				const CDisasmArch * pdaArch = m_ddDoc.Arch();
				if ( !pdaArch || !pdaArch->Lifter() || pdaArch->Lifter()->ReturnAddressBytes() >= 8 ) { return true; }
				CLsCode::MX_TRANSLATION tTrans;
				if ( !m_ddDoc.Lift( _ui64Next, tTrans ) ) { return true; }
				const auto & vRegs = pdaArch->Lifter()->Registers();
				for ( const auto & oOp : tTrans.vOps ) {
					if ( oOp.ui8Opcode != CLsCode::MX_LO_INT_ADD || oOp.ui8Inputs < 2 || oOp.vIn[0].ui8Space != CLsCode::MX_LS_REGISTER || !oOp.vIn[1].IsConstant() ) { continue; }
					const size_t sIdx = pdaArch->Lifter()->ParentOf( oOp.vIn[0] );
					if ( sIdx < vRegs.size() && vRegs[sIdx].ui8Role == CLsCode::MX_RR_STACK_POINTER && oOp.vIn[1].ui64Offset && oOp.vIn[1].ui64Offset < 0x10000 ) { return true; }
				}
				return false;
			}

			/**
			 * Determines whether a call never returns.
			 *
			 * \param _ui64Call The address of the call.
			 * \return Returns true if the code after the call is not reached through it.
			 **/
			virtual bool													NoReturn( uint64_t _ui64Call ) const override {
				MX_DIS_INSTRUCTION diInstr;
				if ( !m_ddDoc.Decode( _ui64Call, diInstr ) || diInstr.ui8Flow != MX_DFL_CALL ) { return false; }
				const CDisasmAnalysis & daAnalysis = m_ddDoc.Analysis();
				for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS; ++I ) {
					if ( daAnalysis.NoReturn( diInstr.ui64Targets[I] ) ) { return true; }
				}
				return !diInstr.ui8TargetCount && diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_MEMORY &&
					(diInstr.oOperands[0].mMemory.ui32Flags & MX_DMF_ADDRESS_KNOWN) && daAnalysis.NoReturn( diInstr.oOperands[0].mMemory.ui64Address );
			}

			/**
			 * Gets the targets of an indirect jump through a table.
			 *
			 * \param _ui64Jump The jump.
			 * \param _vTargets Receives the targets.
			 **/
			virtual void													IndirectTargets( uint64_t _ui64Jump, std::vector<uint64_t> &_vTargets ) const override {
				const CDisasmAnalysis & daAnalysis = m_ddDoc.Analysis();
				const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = daAnalysis.TableOfJump( _ui64Jump );
				if ( !pjtTable ) { return; }
				for ( uint32_t I = 0; I < pjtTable->ui32Count; ++I ) {
					uint64_t ui64T;
					if ( daAnalysis.TableTarget( (*pjtTable), I, ui64T ) ) { _vTargets.push_back( ui64T ); }
				}
			}


		protected :
			// == Members.
			/** The document. */
			const CDisasmDocument &											m_ddDoc;
			/** The function. */
			uint32_t														m_ui32Function;
		};

		/**
		 * Class CBankEnvironment
		 * \brief Memory for running a function to find how it changes the mapper.
		 **/
		class CBankEnvironment : public CLsInterpreter::CEnvironment {
		public :
			CBankEnvironment( const CDisasmDocument &_ddDoc, uint8_t _ui8Fill, const CDisasmDataFlow::MX_BANK &_bBank ) :
				m_ddDoc( _ddDoc ),
				m_bBank( _bBank ),
				m_ui8Fill( _ui8Fill ) {
			}


			// == Functions.
			/**
			 * Reads memory.
			 *
			 * \param _ui8Space The space.
			 * \param _ui64Address The address of the first byte.
			 * \param _pui8Dst Receives the bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns true.
			 **/
			virtual bool													Read( uint8_t /*_ui8Space*/, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) override {
				for ( size_t I = 0; I < _sSize; ++I ) {
					const uint64_t ui64Addr = (_ui64Address + I) & 0xFFFF;
					auto aIt = m_mRam.find( ui64Addr );
					if ( aIt != m_mRam.end() ) {
						_pui8Dst[I] = aIt->second;
						continue;
					}
					uint64_t ui64Value = 0;
					_pui8Dst[I] = m_ddDoc.ReadConstant( ui64Addr, 1, m_bBank, ui64Value ) ? uint8_t( ui64Value ) : m_ui8Fill;
				}
				return true;
			}

			/**
			 * Writes memory.
			 *
			 * \param _ui8Space The space.
			 * \param _ui64Address The address of the first byte.
			 * \param _pui8Src The bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns true.
			 **/
			virtual bool													Write( uint8_t /*_ui8Space*/, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) override {
				for ( size_t I = 0; I < _sSize; ++I ) {
					const uint64_t ui64Addr = (_ui64Address + I) & 0xFFFF;
					if ( m_ddDoc.Source() && m_ddDoc.Source()->MapperWrite( m_ddDoc.SpaceIndex(), ui64Addr, _pui8Src[I], true, m_bBank.ui64State, m_bBank.bKnown ) ) { continue; }
					m_mRam[ui64Addr] = _pui8Src[I];
				}
				return true;
			}

			/**
			 * Runs an intrinsic (undefined results become 0).
			 *
			 * \param _oOp The operation.
			 * \param _iInterpreter The interpreter.
			 * \return Returns true if the intrinsic ran.
			 **/
			virtual bool													Intrinsic( const CLsCode::MX_OP &_oOp, CLsInterpreter &_iInterpreter ) override {
				if ( _oOp.ui32Intrinsic != CLsCode::MX_LI_UNDEFINED ) { return false; }
				if ( _oOp.vOut.Valid() ) { _iInterpreter.Set( _oOp.vOut, CLsValue() ); }
				return true;
			}

			/**
			 * Gets the mapper.
			 *
			 * \return Returns the state of the mapper.
			 **/
			const CDisasmDataFlow::MX_BANK &								Bank() const { return m_bBank; }


		protected :
			// == Members.
			/** The document. */
			const CDisasmDocument &											m_ddDoc;
			/** The mapper. */
			CDisasmDataFlow::MX_BANK										m_bBank;
			/** Memory written. */
			std::map<uint64_t, uint8_t>										m_mRam;
			/** The value of memory never written that is not constant. */
			uint8_t															m_ui8Fill;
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
			m_swsPrefixes[7] = _DEC_WS_CE43B510_flt_;
			m_swsPrefixes[8] = _DEC_WS_ECCFC8C8_dbl_;
			m_swsPrefixes[9] = _DEC_WS_C6280F9F_off_;
			m_swsPrefixes[10] = _DEC_WS_416DED72_asc_;
			m_swsDataPrefixes[0] = _DEC_WS_251FDDB7_j_;
			m_swsDataPrefixes[1] = _DEC_WS_E8B7BE43_a;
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
			m_swsCommentText[10] = _DEC_WS_1A143F63_tail_call;
			m_swsCommentText[11] = _DEC_WS_596437D8_bank_;
			m_swsCommentText[12] = _DEC_WS_47C63ABC_thunk;
			Split( _DEC_WS_1814573E_Call_Jump_Branch_Read_Write_Read_Write_Pointer_Indirect_Jump_Vector_Offset_Switch_Tail_Call, m_vXrefKinds );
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
		m_dpPatches.Clear();
		m_bPatchesSaved = true;
		m_sSpace = 0;
		m_sSpaceInfo = CDisasmSource::MX_SPACE();
		m_bCode = false;
		m_bHardware = false;
		m_upArch.reset();
		m_daAnalysis.Clear();
		m_vLiveCache.clear();
		m_ui64MapRevision = 0;
		m_mBankFunctions.clear();
		m_vLines.clear();
		m_mSourceNames.clear();
		m_mSourceAddresses.clear();
		m_vSourceSymbols.clear();
		m_mLabels.clear();
		m_mComments.clear();
		m_mOverrides.clear();
		m_sKnownCode.clear();
		m_sHintCode.clear();
		m_mData.clear();
		m_mOperands.clear();
		m_mStringNames.clear();
		m_mStringAddresses.clear();
		m_mFlows.clear();
		m_mPurges.clear();
		m_vFarRefs.clear();
		m_vBankers.clear();
		m_bMapper = false;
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
		m_vLiveCache.clear();
		m_upArch = CDisasmArch::Create( sSpace.ui32Architecture, sSpace.ui32Model );
		if ( m_upArch ) {
			try {
				MX_DIS_DECODER_DATA dddData;
				if ( m_upSource->DecoderData( _sSpace, dddData ) ) { m_upArch->SetDecoderData( dddData ); }
			}
			catch ( ... ) {}
		}
		m_bCode = (sSpace.ui32Flags & CDisasmSource::MX_SF_CODE) && m_upArch;
		if ( !m_upArch ) {
			CDisasmSource::MX_SPACE sCode;
			if ( m_upSource->Space( m_upSource->FirstCodeSpace(), sCode ) ) { m_upArch = CDisasmArch::Create( sCode.ui32Architecture, sCode.ui32Model ); }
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
					if ( m_upSource->Space( I, sCandidate ) && sCandidate.ui32Region == m_sSpaceInfo.ui32Region && sCandidate.ui64First == m_sSpaceInfo.ui64First &&
						(sCandidate.ui32Flags & CDisasmSource::MX_SF_BANK_VIEW) == (m_sSpaceInfo.ui32Flags & CDisasmSource::MX_SF_BANK_VIEW) ) {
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
			const uint64_t ui64MapRevision = m_upSource->MappingRevision();
			if ( ui64MapRevision != m_ui64MapRevision ) {
				Analyze( std::move( vBytes ), std::move( vReadable ) );
				return MX_R_ANALYSIS;
			}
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
	 * \param _bFlow If false, nothing found by following the data flow of the function is shown (the height of the stack, targets
	 *	found by tracking registers, and bank changes), which is much faster when many lines are read.
	 * \return Returns false if _sLine is invalid.
	 **/
	bool CDisasmDocument::LineText( size_t _sLine, MX_LINE_TEXT &_ltText, bool _bFlow ) const {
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
						for ( uint8_t I = 0; I < diInstr.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS && !_ltText.bTarget; ++I ) {
							const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
							if ( doOp.ui8Kind != MX_DOK_IMMEDIATE || doOp.ui8ValueBytes < 4 || !m_sSpaceInfo.Contains( doOp.ui64Value ) ) { continue; }
							if ( !(m_daAnalysis.Flags( doOp.ui64Value ) & CDisasmAnalysis::MX_F_READABLE) ) { continue; }
							CSecureWString swsImm;
							int64_t i64ImmOff = 0;
							if ( AddressToSymbol( doOp.ui64Value, swsImm, i64ImmOff ) && !i64ImmOff ) {
								_ltText.ui64Target = doOp.ui64Value;
								_ltText.bTarget = true;
							}
						}
					}
					const CDisasmDataFlow::MX_STEP * psStep = _bFlow ? FlowAt( lLine.ui64Address ) : nullptr;
					if ( psStep && psStep->bStack ) { _ltText.wsStack = StackText( psStep->i64Stack ); }
					const MX_FAR_REF * pfrFar = FarRef( lLine.ui64Address );
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					else if ( pfrFar ) {
						_ltText.wsComment.push_back( wchar_t( 0x2192 ) );
						_ltText.wsComment.push_back( L' ' );
						_ltText.wsComment += m_swsCommentText[11];
						AppendHex( _ltText.wsComment, pfrFar->ui32Bank, 2 );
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
					const bool bArmFamily = m_upArch->Decoder().IsaInfo().ui16Family == MX_DF_ARM;
					if ( _ltText.wsComment.empty() && bArmFamily ) {
						for ( uint8_t I = 0; I < diInstr.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
							const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
							if ( doOp.ui8Kind != MX_DOK_MEMORY || doOp.ui8Access != MX_DAS_READ || (doOp.ui32SizeBits != 32 && doOp.ui32SizeBits != 64) ||
								(doOp.mMemory.ui32Flags & (MX_DMF_PC_RELATIVE | MX_DMF_ADDRESS_KNOWN)) != (MX_DMF_PC_RELATIVE | MX_DMF_ADDRESS_KNOWN) ) { continue; }
							const bool bFloat = diInstr.ui8OperandCount && diInstr.oOperands[0].ui8Kind == MX_DOK_REGISTER && diInstr.oOperands[0].rRegister.ui8Class == MX_DRC_FPU;
							if ( doOp.ui32SizeBits == 64 && !bFloat ) { break; }
							uint8_t ui8Word[8];
							const size_t sBytes = doOp.ui32SizeBits / 8;
							if ( m_daAnalysis.Read( doOp.mMemory.ui64Address, ui8Word, sBytes ) != sBytes ) { break; }
							uint64_t ui64Value = 0;
							for ( size_t J = sBytes; J--; ) { ui64Value = (ui64Value << 8) | ui8Word[J]; }
							_ltText.wsComment.push_back( L'=' );
							_ltText.wsComment.push_back( L' ' );
							if ( bFloat ) {
								if ( sBytes == 4 ) {
									float fValue = 0.0f;
									const uint32_t ui32Bits = uint32_t( ui64Value );
									std::memcpy( &fValue, &ui32Bits, sizeof( fValue ) );
									CDisasmFormatterBase::FormatFloat( fValue, _ltText.wsComment );
								}
								else {
									double dValue = 0.0;
									std::memcpy( &dValue, &ui64Value, sizeof( dValue ) );
									CDisasmFormatterBase::FormatFloat( dValue, _ltText.wsComment );
								}
								break;
							}
							const uint64_t ui64Code = ui64Value & ~uint64_t( 1 );
							uint64_t ui64Item = 0;
							uint32_t ui32Count = 0;
							const uint8_t ui8Type = m_sSpaceInfo.Contains( ui64Value ) ? DataTypeAt( ui64Value, ui64Item, ui32Count ) : uint8_t( MX_DT_BYTE );
							if ( m_sSpaceInfo.Contains( ui64Value ) && (ui8Type == MX_DT_STRING || ui8Type == MX_DT_STRING16) && ui64Item == ui64Value ) {
								_ltText.wsComment.push_back( L'"' );
								_ltText.wsComment += StringLiteral( ui64Item, uint64_t( ui32Count ) * DataTypeSize( ui8Type, 1 ), ui8Type == MX_DT_STRING16, MX_DL_COMMENT_CHARS );
								_ltText.wsComment.push_back( L'"' );
							}
							else if ( (ui64Value & 1) && m_sSpaceInfo.Contains( ui64Code ) && (m_daAnalysis.Flags( ui64Code ) & CDisasmAnalysis::MX_F_CODE_START) ) {
								_ltText.wsComment += AddressName( ui64Code );
								_ltText.wsComment.push_back( L'+' );
								_ltText.wsComment.push_back( L'1' );
							}
							else if ( m_sSpaceInfo.Contains( ui64Value ) ) { _ltText.wsComment += AddressName( ui64Value ); }
							else { m_upArch->AppendNumber( _ltText.wsComment, ui64Value, 1 ); }
							break;
						}
					}
					if ( _ltText.wsComment.empty() && !_ltText.bTarget && (m_upArch->Decoder().IsaInfo().ui8DelaySlots || bArmFamily) ) {
						std::vector<CDisasmAnalysis::MX_XREF> vFrom;
						m_daAnalysis.XrefsFrom( lLine.ui64Address, vFrom );
						for ( const auto & xRef : vFrom ) {
							const bool bData = xRef.ui8Kind == CDisasmAnalysis::MX_XK_READ || xRef.ui8Kind == CDisasmAnalysis::MX_XK_WRITE ||
								xRef.ui8Kind == CDisasmAnalysis::MX_XK_READ_WRITE || xRef.ui8Kind == CDisasmAnalysis::MX_XK_OFFSET || xRef.ui8Kind == CDisasmAnalysis::MX_XK_POINTER;
							const bool bCode = !diInstr.ui8TargetCount && (xRef.ui8Kind == CDisasmAnalysis::MX_XK_JUMP || xRef.ui8Kind == CDisasmAnalysis::MX_XK_CALL);
							if ( !bData && !bCode ) { continue; }
							_ltText.wsComment.push_back( wchar_t( 0x2192 ) );
							_ltText.wsComment.push_back( L' ' );
							_ltText.wsComment += AddressName( xRef.ui64To );
							_ltText.ui64Target = xRef.ui64To;
							_ltText.bTarget = true;
							break;
						}
					}
					if ( _ltText.wsComment.empty() && psStep && psStep->ui8Target != CDisasmDataFlow::MX_TK_NONE && m_sSpaceInfo.Contains( psStep->ui64Target ) ) {
						_ltText.wsComment.push_back( wchar_t( 0x2192 ) );
						_ltText.wsComment.push_back( L' ' );
						_ltText.wsComment += AddressName( psStep->ui64Target );
						_ltText.ui64Target = psStep->ui64Target;
						_ltText.bTarget = true;
					}
					if ( _ltText.wsComment.empty() && psStep && (psStep->bMapper || (psStep->bBankOut.bKnown && !(psStep->bBankOut == psStep->bBankBefore))) ) {
						const uint32_t ui32Bank = FlowBank( psStep->bBankOut );
						if ( ui32Bank != CDisasmSource::MX_SV_NO_BANK ) {
							_ltText.wsComment = m_swsCommentText[11];
							AppendHex( _ltText.wsComment, ui32Bank, 2 );
						}
					}
					if ( _ltText.wsComment.empty() && m_daAnalysis.TailCall( lLine.ui64Address ) ) {
						const uint32_t ui32Func = m_daAnalysis.FunctionStartingAt( lLine.ui64Address );
						_ltText.wsComment = (ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION && m_daAnalysis.Functions()[ui32Func].ui8Thunk != CDisasmAnalysis::MX_TK_NONE) ?
							m_swsCommentText[12] : m_swsCommentText[10];
					}
					if ( _ltText.wsComment.empty() && _ltText.bTarget ) {
						uint64_t ui64Item = 0;
						uint32_t ui32Count = 0;
						const uint8_t ui8Type = DataTypeAt( _ltText.ui64Target, ui64Item, ui32Count );
						if ( (ui8Type == MX_DT_STRING || ui8Type == MX_DT_STRING16) && ui64Item == _ltText.ui64Target ) {
							_ltText.wsComment.push_back( L'"' );
							_ltText.wsComment += StringLiteral( ui64Item, uint64_t( ui32Count ) * DataTypeSize( ui8Type, 1 ), ui8Type == MX_DT_STRING16, MX_DL_COMMENT_CHARS );
							_ltText.wsComment.push_back( L'"' );
						}
					}
					if ( _ltText.wsComment.empty() && _ltText.bUndocumented ) {
						_ltText.wsComment = m_swsCommentText[1];
					}
					break;
				}
				case MX_LK_DEFINED : {
					const uint32_t ui32Elem = std::max<uint32_t>( DataTypeSize( lLine.ui8Type, m_daAnalysis.PointerBytes() ), 1 );
					_ltText.wsBytes = BytesText( lLine.ui64Address, size_t( std::min<uint64_t>( lLine.ui64Size, 8 ) ) );
					if ( m_upArch ) { _ltText.wsMnemonic = m_upArch->DataDirective( ui32Elem ); }
					for ( uint64_t I = 0; I + ui32Elem <= lLine.ui64Size; I += ui32Elem ) {
						if ( I ) {
							_ltText.wsOperands.push_back( L',' );
							_ltText.wsOperands.push_back( L' ' );
						}
						AppendElement( _ltText, lLine.ui8Type, lLine.ui64Address + I );
					}
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
					}
					break;
				}
				case MX_LK_STRING : {
					const bool bUtf16 = lLine.ui8Type == CDisasmAnalysis::MX_SE_UTF16;
					_ltText.wsBytes = BytesText( lLine.ui64Address, size_t( std::min<uint64_t>( lLine.ui64Size, 8 ) ) );
					if ( m_upArch ) { _ltText.wsMnemonic = m_upArch->DataDirective( bUtf16 ? 2 : 1 ); }
					const uint32_t ui32Unit = bUtf16 ? 2 : 1;
					bool bTerminated = false;
					if ( lLine.ui64Size >= ui32Unit ) {
						uint8_t ui8Lo = 1, ui8Hi = 0;
						ReadByte( lLine.ui64Address + lLine.ui64Size - ui32Unit, ui8Lo );
						if ( bUtf16 ) { ReadByte( lLine.ui64Address + lLine.ui64Size - 1, ui8Hi ); }
						bTerminated = !ui8Lo && !ui8Hi;
					}
					MX_DIS_TOKEN dtTok;
					if ( bUtf16 ) { _ltText.wsOperands.push_back( L'L' ); }
					else if ( lLine.ui8Type == CDisasmAnalysis::MX_SE_UTF8 ) {
						for ( uint64_t I = 0; I < lLine.ui64Size; ++I ) {
							uint8_t ui8B = 0;
							if ( ReadByte( lLine.ui64Address + I, ui8B ) && ui8B >= 0x80 ) {
								_ltText.wsOperands.push_back( L'u' );
								_ltText.wsOperands.push_back( L'8' );
								break;
							}
						}
					}
					_ltText.wsOperands.push_back( L'"' );
					_ltText.wsOperands += StringLiteral( lLine.ui64Address, lLine.ui64Size - (bTerminated ? ui32Unit : 0), bUtf16, MX_DL_STRING_CHARS );
					_ltText.wsOperands.push_back( L'"' );
					dtTok.ui32Start = 0;
					dtTok.ui32Length = uint32_t( _ltText.wsOperands.size() );
					dtTok.ui8Kind = MX_DTK_STRING;
					_ltText.vTokens.push_back( dtTok );
					if ( bTerminated ) {
						_ltText.wsOperands.push_back( L',' );
						_ltText.wsOperands.push_back( L' ' );
						dtTok.ui32Start = uint32_t( _ltText.wsOperands.size() );
						_ltText.wsOperands.push_back( L'0' );
						dtTok.ui32Length = 1;
						dtTok.ui8Kind = MX_DTK_IMMEDIATE;
						_ltText.vTokens.push_back( dtTok );
					}
					if ( !swsUser.empty() ) {
						_ltText.wsComment = swsUser;
						_ltText.bUserComment = true;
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
	 * Decodes the instruction at an address for following control flow (a delay slot takes the flow of its branch; see
	 *	CDisasmAnalysis::DecodeFlow()).
	 *
	 * \param _ui64Address The address.
	 * \param _diInstruction Receives the instruction.
	 * \param _ui64FlowFrom Receives the address of the instruction whose flow _diInstruction has.
	 * \return Returns true if an instruction was decoded.
	 **/
	bool CDisasmDocument::DecodeFlow( uint64_t _ui64Address, MX_DIS_INSTRUCTION &_diInstruction, uint64_t &_ui64FlowFrom ) const {
		_ui64FlowFrom = _ui64Address;
		if ( !m_bCode || !m_upArch ) {
			_diInstruction = MX_DIS_INSTRUCTION();
			return false;
		}
		m_daAnalysis.DecodeFlow( m_upArch->Decoder(), _ui64Address, MX_DDL_FULL, _diInstruction, _ui64FlowFrom );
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
	 * Gets the user's comments of the space being viewed (and its banks).
	 *
	 * \param _vComments Receives the addresses and comments, sorted by address.
	 **/
	void CDisasmDocument::UserComments( std::vector<std::pair<uint64_t, CSecureWString>> &_vComments ) const {
		_vComments.clear();
		try {
			for ( const auto & cComment : m_mComments ) {
				if ( cComment.first.ui32Space != m_sSpaceInfo.ui32Region ) { continue; }
				if ( KeyOf( cComment.first.ui64Address ).ui32Bank != cComment.first.ui32Bank ) { continue; }
				_vComments.emplace_back( cComment.first.ui64Address, cComment.second );
			}
			std::stable_sort( _vComments.begin(), _vComments.end(), []( const auto &_pA, const auto &_pB ) { return _pA.first < _pB.first; } );
		}
		catch ( ... ) { _vComments.clear(); }
	}

	/**
	 * Gets the user's data definitions of the space being viewed (and its banks).
	 *
	 * \param _vDefs Receives the addresses and definitions, sorted by address.
	 **/
	void CDisasmDocument::DataDefs( std::vector<std::pair<uint64_t, MX_DATA_DEF>> &_vDefs ) const {
		_vDefs.clear();
		try {
			for ( const auto & dDef : m_mData ) {
				if ( dDef.first.ui32Space != m_sSpaceInfo.ui32Region ) { continue; }
				if ( KeyOf( dDef.first.ui64Address ).ui32Bank != dDef.first.ui32Bank ) { continue; }
				_vDefs.emplace_back( dDef.first.ui64Address, dDef.second );
			}
			std::stable_sort( _vDefs.begin(), _vDefs.end(), []( const auto &_pA, const auto &_pB ) { return _pA.first < _pB.first; } );
		}
		catch ( ... ) { _vDefs.clear(); }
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
			uint64_t ui64Item = _ui64Address;
			const CDisasmAnalysis::MX_STRING * psString = m_daAnalysis.StringAt( _ui64Address );
			MX_DATA_DEF ddDef;
			if ( psString ) { ui64Item = psString->ui64Address; }
			else if ( !m_mData.empty() && DataDefAt( _ui64Address, ui64Item, ddDef ) ) {}
			if ( ui64Item != _ui64Address ) {
				int64_t i64ItemOff = 0;
				if ( AddressToSymbol( ui64Item, _swsName, i64ItemOff ) && !i64ItemOff ) {
					_i64Offset = int64_t( _ui64Address - ui64Item );
					return true;
				}
			}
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
			auto aStr = m_mStringAddresses.find( _swsName );
			if ( aStr != m_mStringAddresses.end() && UserLabel( aStr->second ).empty() ) {
				_ui64Address = aStr->second;
				return true;
			}
			if ( _swsName.size() > m_swsDataPrefixes[0].size() && _swsName.compare( 0, m_swsDataPrefixes[0].size(), m_swsDataPrefixes[0] ) == 0 ) {
				const auto & vFuncs = m_daAnalysis.Functions();
				for ( uint32_t F = 0; F < uint32_t( vFuncs.size() ); ++F ) {
					if ( vFuncs[F].ui8Thunk == CDisasmAnalysis::MX_TK_NONE || !UserLabel( vFuncs[F].ui64Start ).empty() ) { continue; }
					CSecureWString swsThunk;
					if ( ThunkName( F, 0, swsThunk ) && swsThunk == _swsName ) {
						_ui64Address = vFuncs[F].ui64Start;
						return true;
					}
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
			const CDisasmAnalysis::MX_STRING * psString = nullptr;
			std::map<MX_KEY, MX_DATA_DEF>::const_iterator aDef;
			uint32_t ui32Access = 0;
			auto fReadable = [&]( uint64_t _ui64Address, uint64_t _ui64Size ) {
				for ( uint64_t I = 0; I < _ui64Size; ++I ) {
					if ( !(m_daAnalysis.Flags( _ui64Address + I ) & CDisasmAnalysis::MX_F_READABLE) ) { return false; }
				}
				return true;
			};
			auto fWhole = [&]( uint64_t _ui64Address, uint64_t _ui64Size ) {
				for ( uint64_t I = 1; I < _ui64Size; ++I ) {
					if ( BreaksData( _ui64Address + I ) || (m_daAnalysis.Flags( _ui64Address + I ) & CDisasmAnalysis::MX_F_LABEL) ) { return false; }
				}
				return !m_daAnalysis.StringAt( _ui64Address );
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
				if ( (ui8Flags & (CDisasmAnalysis::MX_F_LABEL | CDisasmAnalysis::MX_F_FUNCTION | CDisasmAnalysis::MX_F_ENTRY)) || m_mLabels.count( KeyOf( ui64Addr ) ) ||
					(!m_mStringNames.empty() && m_mStringNames.count( ui64Addr )) ) {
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
				else if ( !m_mData.empty() && (aDef = m_mData.find( KeyOf( ui64Addr ) )) != m_mData.end() && DataTypeSize( aDef->second.ui8Type, m_daAnalysis.PointerBytes() ) ) {
					const uint8_t ui8Type = aDef->second.ui8Type;
					const uint64_t ui64Elem = DataTypeSize( ui8Type, m_daAnalysis.PointerBytes() );
					uint64_t ui64Count = aDef->second.ui32Count;
					while ( ui64Count && (ui64Addr + ui64Count * ui64Elem > ui64End || !fReadable( ui64Addr, ui64Count * ui64Elem )) ) { --ui64Count; }
					if ( !ui64Count ) { ui64Count = 1; }
					if ( ui8Type == MX_DT_STRING || ui8Type == MX_DT_STRING16 ) {
						lLine.ui8Kind = MX_LK_STRING;
						lLine.ui8Type = ui8Type == MX_DT_STRING16 ? uint8_t( CDisasmAnalysis::MX_SE_UTF16 ) : uint8_t( CDisasmAnalysis::MX_SE_UTF8 );
						lLine.ui64Size = ui64Count * ui64Elem;
					}
					else {
						const uint64_t ui64PerElem = std::max<uint64_t>( ui64PerLine / ui64Elem, 1 );
						lLine.ui8Kind = MX_LK_DEFINED;
						lLine.ui8Type = ui8Type;
						while ( ui64Count > ui64PerElem ) {
							lLine.ui64Size = ui64PerElem * ui64Elem;
							m_vLines.push_back( lLine );
							lLine.ui64Address += lLine.ui64Size;
							ui64Count -= ui64PerElem;
						}
						lLine.ui64Size = ui64Count * ui64Elem;
					}
					m_vLines.push_back( lLine );
					ui64Addr = lLine.ui64Address + lLine.ui64Size;
					continue;
				}
				else if ( (psString = m_daAnalysis.StringAt( ui64Addr )) != nullptr && psString->ui64Address == ui64Addr ) {
					lLine.ui8Kind = MX_LK_STRING;
					lLine.ui8Type = psString->ui8Encoding;
					lLine.ui64Size = psString->ui32Bytes;
				}
				else if ( (ui8Flags & CDisasmAnalysis::MX_F_LABEL) && (ui32Access = m_daAnalysis.AccessSize( ui64Addr )) >= 2 && ui32Access <= 8 && !(ui32Access & (ui32Access - 1)) &&
					ui64Addr + ui32Access <= ui64End && fReadable( ui64Addr, ui32Access ) && fWhole( ui64Addr, ui32Access ) ) {
					lLine.ui8Kind = MX_LK_DEFINED;
					lLine.ui8Type = ui32Access == 2 ? uint8_t( MX_DT_WORD ) : (ui32Access == 4 ? uint8_t( MX_DT_DWORD ) : uint8_t( MX_DT_QWORD ));
					lLine.ui64Size = ui32Access;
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
			std::vector<size_t> vStarts;
			{
				std::vector<CDisasmSource::MX_SEGMENT> vSegments;
				m_upSource->Segments( m_sSpace, vSegments );
				for ( const auto & sSeg : vSegments ) {
					if ( sSeg.ui64First > m_sSpaceInfo.ui64First && sSeg.ui64First - m_sSpaceInfo.ui64First < sSize ) { vStarts.push_back( size_t( sSeg.ui64First - m_sSpaceInfo.ui64First ) ); }
				}
				std::sort( vStarts.begin(), vStarts.end() );
			}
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
				size_t sNext = sPos + (0x100 - (sPos & 0xFF));
				const auto aStart = std::upper_bound( vStarts.begin(), vStarts.end(), sPos );
				if ( aStart != vStarts.end() && (*aStart) < sNext ) { sNext = (*aStart); }
				sPos = sNext;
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
		m_bAnalysisStale = false;
		m_ui64MapRevision = m_upSource ? m_upSource->MappingRevision() : 0;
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
						eEntry.ui32Mode = sSym.ui32Mode;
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
				iInput.ui8Strings = iInput.ui8PointerBytes >= 4 ? uint8_t( CDisasmAnalysis::MX_SS_ALL ) : uint8_t( CDisasmAnalysis::MX_SS_REFERENCED );
			}
			for ( const auto & dDef : m_mData ) {
				if ( dDef.first.ui32Space != m_sSpaceInfo.ui32Region || !m_sSpaceInfo.Contains( dDef.first.ui64Address ) ) { continue; }
				if ( KeyOf( dDef.first.ui64Address ).ui32Bank != dDef.first.ui32Bank ) { continue; }
				const uint64_t ui64Size = uint64_t( dDef.second.ui32Count ) * DataTypeSize( dDef.second.ui8Type, iInput.ui8PointerBytes );
				if ( ui64Size ) { iInput.vData.emplace_back( dDef.first.ui64Address, ui64Size ); }
			}
			m_mFlows.clear();
			m_mPurges.clear();
			m_vFarRefs.clear();
			m_vBankers.clear();
			uint64_t ui64State = 0;
			m_bMapper = m_bCode && m_upSource && m_upArch && m_upArch->Lifter() && m_upSource->MapperState( m_sSpace, 0, ui64State );
			const bool bCache = m_bCode && !m_bMapper && m_upSource && m_upSource->Live() && iInput.vBytes.size() <= MX_DL_LIVE_CACHE_BYTES;
			if ( bCache ) {
				for ( size_t I = 0; I < m_vLiveCache.size(); ++I ) {
					if ( !CDisasmAnalysis::SameInput( m_vLiveCache[I].iInput, iInput ) ) { continue; }
					m_daAnalysis = m_vLiveCache[I].daAnalysis;
					if ( I ) { std::rotate( m_vLiveCache.begin(), m_vLiveCache.begin() + I, m_vLiveCache.begin() + I + 1 ); }
					RememberBankFunctions();
					NameStrings();
					BuildLines();
					return;
				}
			}
			CDisasmAnalysis::MX_INPUT iKey;
			if ( bCache ) { iKey = iInput; }
			if ( m_bCode ) {
				for ( const auto & bFunc : m_mBankFunctions ) {
					if ( bFunc.first.ui32Space != m_sSpaceInfo.ui32Region || !m_sSpaceInfo.Contains( bFunc.first.ui64Address ) ) { continue; }
					if ( KeyOf( bFunc.first.ui64Address ).ui32Bank != bFunc.first.ui32Bank ) { continue; }
					CDisasmAnalysis::MX_ENTRY eEntry;
					eEntry.ui64Address = bFunc.first.ui64Address;
					eEntry.ui8Kind = CDisasmAnalysis::MX_EK_OTHER;
					eEntry.ui32Mode = bFunc.second;
					iInput.vEntries.push_back( eEntry );
				}
			}
			if ( m_upArch ) {
				const bool bEager = m_bCode && m_upArch->Lifter() && iInput.vBytes.size() <= 0x100000;
				CDisasmAnalysis::MX_INPUT iCopy;
				if ( bEager ) { iCopy = iInput; }
				m_daAnalysis.Analyze( m_upArch->Decoder(), std::move( iInput ) );
				if ( bEager && m_daAnalysis.Stats().ui64Instructions <= MX_DL_FLOW_EAGER ) {
					FindBankers();
					std::vector<uint64_t> vNoFollow;
					std::vector<std::pair<uint64_t, uint8_t>> vCode;
					FindFarRefs( vNoFollow, vCode );
					if ( !vNoFollow.empty() || !vCode.empty() ) {
						iCopy.vNoFollow = std::move( vNoFollow );
						for ( const auto & pCode : vCode ) {
							if ( !iCopy.mOverrides.count( pCode.first ) ) { iCopy.mOverrides[pCode.first] = pCode.second; }
						}
						const std::vector<MX_FAR_REF> vFar = m_vFarRefs;
						m_daAnalysis.Analyze( m_upArch->Decoder(), std::move( iCopy ) );
						m_mFlows.clear();
						m_mPurges.clear();
						FindBankers();
						std::vector<uint64_t> vIgnore;
						std::vector<std::pair<uint64_t, uint8_t>> vIgnoreCode;
						FindFarRefs( vIgnore, vIgnoreCode );
						for ( const auto & frRef : vFar ) {
							if ( !FarRef( frRef.ui64From ) ) { m_vFarRefs.push_back( frRef ); }
						}
						std::sort( m_vFarRefs.begin(), m_vFarRefs.end(), []( const MX_FAR_REF &_frL, const MX_FAR_REF &_frR ) { return _frL.ui64From < _frR.ui64From; } );
					}
				}
			}
			else { m_daAnalysis.Clear(); }
			RememberBankFunctions();
			if ( bCache ) {
				try {
					MX_LIVE_ANALYSIS laEntry;
					laEntry.iInput = std::move( iKey );
					laEntry.daAnalysis = m_daAnalysis;
					if ( m_vLiveCache.size() >= MX_DL_LIVE_CACHE ) { m_vLiveCache.pop_back(); }
					m_vLiveCache.insert( m_vLiveCache.begin(), std::move( laEntry ) );
				}
				catch ( ... ) { m_vLiveCache.clear(); }
			}
			NameStrings();
		}
		catch ( ... ) {
			m_daAnalysis.Clear();
			m_vLiveCache.clear();
			m_vFarRefs.clear();
			m_mStringNames.clear();
			m_mStringAddresses.clear();
		}
		BuildLines();
	}

	/**
	 * Remembers, by bank, the functions the analysis found in banked live memory, so they are entry points whenever their bank is seen
	 *	again (mapped in, or in a bank view).
	 **/
	void CDisasmDocument::RememberBankFunctions() {
		if ( !m_upSource || !m_upSource->Live() || !m_bCode ) { return; }
		try {
			for ( const auto & fFunc : m_daAnalysis.Functions() ) {
				const MX_KEY kKey = KeyOf( fFunc.ui64Start );
				if ( kKey.ui32Bank == CDisasmSource::MX_SV_NO_BANK ) { continue; }
				if ( m_mBankFunctions.size() >= MX_DL_BANK_FUNCTIONS && !m_mBankFunctions.count( kKey ) ) { break; }
				m_mBankFunctions[kKey] = m_daAnalysis.ModeAt( fFunc.ui64Start );
			}
		}
		catch ( ... ) {}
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
		if ( !m_mStringNames.empty() && !(ui8Flags & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START)) ) {
			auto aStr = m_mStringNames.find( _ui64Address );
			if ( aStr != m_mStringNames.end() ) {
				_swsName = aStr->second;
				return true;
			}
		}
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
		if ( ui8Flags & CDisasmAnalysis::MX_F_FUNCTION ) {
			const uint32_t ui32Func = m_daAnalysis.FunctionStartingAt( _ui64Address );
			if ( ui32Func != CDisasmAnalysis::MX_AV_NO_FUNCTION && m_daAnalysis.Functions()[ui32Func].ui8Thunk != CDisasmAnalysis::MX_TK_NONE &&
				ThunkName( ui32Func, 0, _swsName ) ) { return true; }
		}
		size_t sPrefix;
		const CDisasmAnalysis::MX_JUMP_TABLE * pjtTable = m_daAnalysis.TableAt( _ui64Address );
		MX_DATA_DEF ddDef;
		uint64_t ui64DefStart = 0;
		if ( ui8Flags & CDisasmAnalysis::MX_F_FUNCTION ) { sPrefix = 0; }
		else if ( ui8Flags & CDisasmAnalysis::MX_F_CODE_START ) { sPrefix = 1; }
		else if ( pjtTable && pjtTable->ui64Table == _ui64Address ) { sPrefix = 6; }
		else if ( !m_mData.empty() && DataDefAt( _ui64Address, ui64DefStart, ddDef ) && ui64DefStart == _ui64Address ) {
			switch ( ddDef.ui8Type ) {
				case MX_DT_WORD : { sPrefix = 3; break; }
				case MX_DT_DWORD : { sPrefix = 4; break; }
				case MX_DT_QWORD : { sPrefix = 5; break; }
				case MX_DT_FLOAT : { sPrefix = 7; break; }
				case MX_DT_DOUBLE : { sPrefix = 8; break; }
				case MX_DT_POINTER : { sPrefix = 9; break; }
				case MX_DT_STRING : {}
				case MX_DT_STRING16 : { sPrefix = 10; break; }
				default : { sPrefix = 2; }
			}
		}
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
		if ( !m_mData.empty() && m_mData.count( KeyOf( _ui64Address ) ) ) { return true; }
		const CDisasmAnalysis::MX_STRING * psString = m_daAnalysis.StringAt( _ui64Address );
		if ( psString && psString->ui64Address == _ui64Address ) { return true; }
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

	/**
	 * Gets the size of an element of defined data.
	 *
	 * \param _ui8Type The MX_DATA_TYPES value.
	 * \param _ui32PointerBytes The size of a pointer.
	 * \return Returns the size, in bytes (0 for MX_DT_NONE).
	 **/
	uint32_t CDisasmDocument::DataTypeSize( uint8_t _ui8Type, uint32_t _ui32PointerBytes ) {
		switch ( _ui8Type ) {
			case MX_DT_BYTE : {}
			case MX_DT_STRING : { return 1; }
			case MX_DT_WORD : {}
			case MX_DT_STRING16 : { return 2; }
			case MX_DT_DWORD : {}
			case MX_DT_FLOAT : { return 4; }
			case MX_DT_QWORD : {}
			case MX_DT_DOUBLE : { return 8; }
			case MX_DT_POINTER : { return std::clamp<uint32_t>( _ui32PointerBytes, 1, 8 ); }
			default : { return 0; }
		}
	}

	/**
	 * Defines data (replacing definitions it overlaps) and analyzes again.
	 *
	 * \param _ui64Address The first address.
	 * \param _ui8Type The MX_DATA_TYPES value.
	 * \param _ui32Count The number of elements, or 0 for one element (or, for strings, up to and including the terminator).
	 * \return Returns true if the data was defined.
	 **/
	bool CDisasmDocument::SetDataDef( uint64_t _ui64Address, uint8_t _ui8Type, uint32_t _ui32Count ) {
		if ( _ui8Type == MX_DT_NONE ) { return RemoveDataDef( _ui64Address ); }
		const uint32_t ui32Elem = DataTypeSize( _ui8Type, m_daAnalysis.PointerBytes() );
		if ( !ui32Elem || !m_sSpaceInfo.Contains( _ui64Address ) ) { return false; }
		try {
			uint32_t ui32Count = _ui32Count;
			if ( !ui32Count ) {
				ui32Count = 1;
				if ( _ui8Type == MX_DT_STRING || _ui8Type == MX_DT_STRING16 ) {
					ui32Count = StringLength( _ui64Address, _ui8Type == MX_DT_STRING16 );
					if ( !ui32Count ) {
						const uint64_t ui64Run = std::min<uint64_t>( m_daAnalysis.ReadableRun( _ui64Address ) / ui32Elem, 32 );
						ui32Count = uint32_t( std::max<uint64_t>( ui64Run, 1 ) );
					}
				}
			}
			const uint64_t ui64Readable = m_daAnalysis.ReadableRun( _ui64Address ) / ui32Elem;
			ui32Count = uint32_t( std::min<uint64_t>( ui32Count, std::max<uint64_t>( ui64Readable, 1 ) ) );
			const MX_KEY kKey = KeyOf( _ui64Address );
			const uint64_t ui64End = _ui64Address + uint64_t( ui32Count ) * ui32Elem;
			for ( auto aIt = m_mData.begin(); aIt != m_mData.end(); ) {
				const MX_KEY & kOther = aIt->first;
				const uint64_t ui64OtherEnd = kOther.ui64Address + uint64_t( aIt->second.ui32Count ) * DataTypeSize( aIt->second.ui8Type, m_daAnalysis.PointerBytes() );
				if ( kOther.ui32Space == kKey.ui32Space && kOther.ui32Bank == kKey.ui32Bank && kOther.ui64Address < ui64End && _ui64Address < ui64OtherEnd ) { aIt = m_mData.erase( aIt ); }
				else { ++aIt; }
			}
			MX_DATA_DEF ddDef;
			ddDef.ui8Type = _ui8Type;
			ddDef.ui32Count = ui32Count;
			m_mData[kKey] = ddDef;
			if ( m_mOverrides.count( kKey ) && (m_mOverrides[kKey] == CDisasmAnalysis::MX_O_CODE || m_mOverrides[kKey] == CDisasmAnalysis::MX_O_CODE_ALT) ) { m_mOverrides.erase( kKey ); }
		}
		catch ( ... ) { return false; }
		Reanalyze();
		return true;
	}

	/**
	 * Removes the definition that holds an address and analyzes again.
	 *
	 * \param _ui64Address The address.
	 * \return Returns true if a definition was removed.
	 **/
	bool CDisasmDocument::RemoveDataDef( uint64_t _ui64Address ) {
		uint64_t ui64Start = 0;
		MX_DATA_DEF ddDef;
		if ( !DataDefAt( _ui64Address, ui64Start, ddDef ) ) { return false; }
		m_mData.erase( KeyOf( ui64Start ) );
		Reanalyze();
		return true;
	}

	/**
	 * Gets the definition the user made that holds an address.
	 *
	 * \param _ui64Address The address.
	 * \param _ui64Start Receives the first address of the definition.
	 * \param _ddDef Receives the definition.
	 * \return Returns true if the address is in a definition.
	 **/
	bool CDisasmDocument::DataDefAt( uint64_t _ui64Address, uint64_t &_ui64Start, MX_DATA_DEF &_ddDef ) const {
		if ( m_mData.empty() ) { return false; }
		const MX_KEY kKey = KeyOf( _ui64Address );
		auto aIt = m_mData.upper_bound( kKey );
		if ( aIt == m_mData.begin() ) { return false; }
		--aIt;
		if ( aIt->first.ui32Space != kKey.ui32Space || aIt->first.ui32Bank != kKey.ui32Bank ) { return false; }
		const uint64_t ui64Size = uint64_t( aIt->second.ui32Count ) * DataTypeSize( aIt->second.ui8Type, m_daAnalysis.PointerBytes() );
		if ( _ui64Address - aIt->first.ui64Address >= ui64Size ) { return false; }
		_ui64Start = aIt->first.ui64Address;
		_ddDef = aIt->second;
		return true;
	}

	/**
	 * Gets the type of the data item that holds an address: the user's definition, a string found by the analysis, or the size the code
	 *	reads it with.
	 *
	 * \param _ui64Address The address.
	 * \param _ui64Start Receives the first address of the item.
	 * \param _ui32Count Receives the number of elements.
	 * \return Returns an MX_DATA_TYPES value (MX_DT_NONE if the address is not a data item).
	 **/
	uint8_t CDisasmDocument::DataTypeAt( uint64_t _ui64Address, uint64_t &_ui64Start, uint32_t &_ui32Count ) const {
		MX_DATA_DEF ddDef;
		if ( DataDefAt( _ui64Address, _ui64Start, ddDef ) ) {
			_ui32Count = ddDef.ui32Count;
			return ddDef.ui8Type;
		}
		const CDisasmAnalysis::MX_STRING * psString = m_daAnalysis.StringAt( _ui64Address );
		if ( psString ) {
			_ui64Start = psString->ui64Address;
			if ( psString->ui8Encoding == CDisasmAnalysis::MX_SE_UTF16 ) {
				_ui32Count = psString->ui32Bytes / 2;
				return MX_DT_STRING16;
			}
			_ui32Count = psString->ui32Bytes;
			return MX_DT_STRING;
		}
		const uint8_t ui8Flags = m_daAnalysis.Flags( _ui64Address );
		if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) || (ui8Flags & (CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_CODE_START)) ) { return MX_DT_NONE; }
		_ui64Start = _ui64Address;
		_ui32Count = 1;
		switch ( m_daAnalysis.AccessSize( _ui64Address ) ) {
			case 2 : { return MX_DT_WORD; }
			case 4 : { return MX_DT_DWORD; }
			case 8 : { return MX_DT_QWORD; }
			default : { return MX_DT_BYTE; }
		}
	}

	/**
	 * Sets how an operand is shown.
	 *
	 * \param _ui64Instruction The address of the instruction.
	 * \param _ui8Operand The index of the operand.
	 * \param _ui8Kind The MX_OPERAND_KINDS value.
	 * \param _swsEnum The enumeration (MX_OK_ENUM).
	 **/
	void CDisasmDocument::SetOperandFormat( uint64_t _ui64Instruction, uint8_t _ui8Operand, uint8_t _ui8Kind, const CSecureWString &_swsEnum ) {
		try {
			const auto kKey = std::make_pair( KeyOf( _ui64Instruction ), _ui8Operand );
			if ( _ui8Kind == MX_OK_DEFAULT ) { m_mOperands.erase( kKey ); }
			else {
				MX_OPERAND_FORMAT ofFormat;
				ofFormat.ui8Kind = _ui8Kind;
				ofFormat.swsEnum = _swsEnum;
				m_mOperands[kKey] = ofFormat;
			}
		}
		catch ( ... ) {}
		++m_ui64Revision;
	}

	/**
	 * Gets how an operand is shown.
	 *
	 * \param _ui64Instruction The address of the instruction.
	 * \param _ui8Operand The index of the operand.
	 * \return Returns the format.
	 **/
	CDisasmDocument::MX_OPERAND_FORMAT CDisasmDocument::OperandFormatAt( uint64_t _ui64Instruction, uint8_t _ui8Operand ) const {
		if ( m_mOperands.empty() ) { return MX_OPERAND_FORMAT(); }
		auto aIt = m_mOperands.find( std::make_pair( KeyOf( _ui64Instruction ), _ui8Operand ) );
		return aIt == m_mOperands.end() ? MX_OPERAND_FORMAT() : aIt->second;
	}

	/**
	 * Finds the operand of an instruction whose display can be changed (the first immediate, else the first displacement).
	 *
	 * \param _ui64Instruction The address of the instruction.
	 * \param _ui8Operand Receives the index of the operand.
	 * \param _ui64Value Receives the value shown.
	 * \param _ui32Bits Receives the size of the value, in bits.
	 * \return Returns false if the instruction has no such operand.
	 **/
	bool CDisasmDocument::FormattableOperand( uint64_t _ui64Instruction, uint8_t &_ui8Operand, uint64_t &_ui64Value, uint32_t &_ui32Bits ) const {
		if ( !(m_daAnalysis.Flags( _ui64Instruction ) & CDisasmAnalysis::MX_F_CODE_START) ) { return false; }
		MX_DIS_INSTRUCTION diInstr;
		if ( !Decode( _ui64Instruction, diInstr ) ) { return false; }
		for ( uint8_t I = 0; I < diInstr.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) {
			const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
			if ( doOp.ui8Kind != MX_DOK_IMMEDIATE ) { continue; }
			_ui8Operand = I;
			_ui64Value = doOp.ui64Value;
			_ui32Bits = doOp.ui32SizeBits ? doOp.ui32SizeBits : 8;
			return true;
		}
		if ( m_daAnalysis.PointerBytes() < 4 ) { return false; }
		for ( uint8_t I = 0; I < diInstr.ui8ExplicitOperands && I < MX_DL_MAX_OPERANDS; ++I ) {
			const MX_DIS_OPERAND & doOp = diInstr.oOperands[I];
			if ( doOp.ui8Kind != MX_DOK_MEMORY ) { continue; }
			const MX_DIS_MEMORY & dmMem = doOp.mMemory;
			if ( !(dmMem.ui32Flags & MX_DMF_DISPLACEMENT) || !(dmMem.rBase.Valid() || dmMem.rIndex.Valid()) || (dmMem.ui32Flags & MX_DMF_PC_RELATIVE) || !dmMem.i64Displacement ) { continue; }
			_ui8Operand = I;
			_ui64Value = uint64_t( dmMem.i64Displacement < 0 ? -dmMem.i64Displacement : dmMem.i64Displacement );
			_ui32Bits = dmMem.ui16AddressBits ? dmMem.ui16AddressBits : 64;
			return true;
		}
		return false;
	}

	/**
	 * Replaces the enumerations.
	 *
	 * \param _vEnums The enumerations.
	 **/
	void CDisasmDocument::SetEnums( std::vector<CDisasmEnums::MX_ENUM> &&_vEnums ) {
		m_vEnums = std::move( _vEnums );
		++m_ui64Revision;
	}

	/**
	 * Gets how an operand is shown (implements CDisasmSymbols).
	 *
	 * \param _ui64Instruction The address of the instruction.
	 * \param _ui8Operand The index of the operand.
	 * \param _ui64Value The value shown.
	 * \param _ui32Bits The size of the value, in bits.
	 * \param _dofFormat Receives the format.
	 * \return Returns true if the operand is not shown the default way.
	 **/
	bool CDisasmDocument::OperandFormat( uint64_t _ui64Instruction, uint8_t _ui8Operand, uint64_t _ui64Value, uint32_t _ui32Bits, MX_DIS_OPERAND_FORMAT &_dofFormat ) const {
		if ( m_mOperands.empty() ) { return false; }
		try {
			const MX_OPERAND_FORMAT ofFormat = OperandFormatAt( _ui64Instruction, _ui8Operand );
			switch ( ofFormat.ui8Kind ) {
				case MX_OK_HEX : { _dofFormat.ui8Kind = MX_DOFK_HEX; return true; }
				case MX_OK_DECIMAL : { _dofFormat.ui8Kind = MX_DOFK_DECIMAL; return true; }
				case MX_OK_BINARY : { _dofFormat.ui8Kind = MX_DOFK_BINARY; return true; }
				case MX_OK_OCTAL : { _dofFormat.ui8Kind = MX_DOFK_OCTAL; return true; }
				case MX_OK_CHAR : { _dofFormat.ui8Kind = MX_DOFK_CHAR; return true; }
				case MX_OK_OFFSET : {
					CSecureWString swsName;
					int64_t i64Off = 0;
					if ( !AddressToSymbol( _ui64Value, swsName, i64Off ) ) {
						_dofFormat.ui8Kind = MX_DOFK_HEX;
						return true;
					}
					_dofFormat.ui8Kind = MX_DOFK_TEXT;
					_dofFormat.wsText = swsName;
					if ( i64Off ) {
						_dofFormat.wsText.push_back( L'+' );
						AppendNumber( _dofFormat.wsText, uint64_t( i64Off ), 1 );
					}
					_dofFormat.ui8Token = MX_DTK_SYMBOL;
					_dofFormat.bAddress = true;
					return true;
				}
				case MX_OK_ENUM : {
					const size_t sEnum = CDisasmEnums::Find( m_vEnums, ofFormat.swsEnum );
					if ( sEnum == SIZE_MAX ) { return false; }
					std::wstring wsText;
					if ( !CDisasmEnums::Format( m_vEnums[sEnum], _ui64Value, _ui32Bits, wsText ) ) { return false; }
					_dofFormat.ui8Kind = MX_DOFK_TEXT;
					_dofFormat.wsText = wsText;
					_dofFormat.ui8Token = MX_DTK_SYMBOL;
					return true;
				}
				default : { return false; }
			}
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the data flow of a function (found when first asked for and kept until the analysis changes).
	 *
	 * \param _ui32Function The index of the function.
	 * \return Returns the results, or nullptr if the instruction set has no translation into LS-code.
	 **/
	const CDisasmDataFlow::MX_RESULT * CDisasmDocument::FunctionFlow( uint32_t _ui32Function ) const {
		if ( !m_bCode || !m_upArch || !m_upArch->Lifter() || _ui32Function >= m_daAnalysis.Functions().size() ) { return nullptr; }
		try {
			auto aIt = m_mFlows.find( _ui32Function );
			if ( aIt != m_mFlows.end() ) { return &aIt->second; }
			if ( m_mFlows.size() >= MX_DL_FLOW_CACHE ) { m_mFlows.clear(); }
			const uint64_t ui64Start = m_daAnalysis.Functions()[_ui32Function].ui64Start;
			CDocFlowContext dfcContext( (*this), _ui32Function );
			CDisasmDataFlow::MX_RESULT rResult;
			if ( !CDisasmDataFlow::Run( (*m_upArch->Lifter()), dfcContext, ui64Start, EntryBank( ui64Start ), rResult ) ) { return nullptr; }
			return &m_mFlows.emplace( _ui32Function, std::move( rResult ) ).first->second;
		}
		catch ( ... ) { return nullptr; }
	}

	/**
	 * Gets what the data flow knows before an instruction.
	 *
	 * \param _ui64Address The address of the instruction.
	 * \return Returns the step, or nullptr.
	 **/
	const CDisasmDataFlow::MX_STEP * CDisasmDocument::FlowAt( uint64_t _ui64Address ) const {
		const uint32_t ui32Func = m_daAnalysis.FunctionAt( _ui64Address );
		if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { return nullptr; }
		const CDisasmDataFlow::MX_RESULT * prResult = FunctionFlow( ui32Func );
		return prResult ? prResult->Step( _ui64Address ) : nullptr;
	}

	/**
	 * Gets the bank a state of the mapper selects.
	 *
	 * \param _bBank The state.
	 * \return Returns the bank, or CDisasmSource::MX_SV_NO_BANK if it is unknown.
	 **/
	uint32_t CDisasmDocument::FlowBank( const CDisasmDataFlow::MX_BANK &_bBank ) const {
		if ( !m_bMapper || !_bBank.bKnown || !m_upSource ) { return CDisasmSource::MX_SV_NO_BANK; }
		return m_upSource->MapperBank( m_sSpace, _bBank.ui64State );
	}

	/**
	 * Finds a call or jump that reaches code in another bank.
	 *
	 * \param _ui64From The address of the call or jump.
	 * \return Returns the reference, or nullptr.
	 **/
	const CDisasmDocument::MX_FAR_REF * CDisasmDocument::FarRef( uint64_t _ui64From ) const {
		auto aIt = std::lower_bound( m_vFarRefs.begin(), m_vFarRefs.end(), _ui64From, []( const MX_FAR_REF &_frR, uint64_t _ui64A ) { return _frR.ui64From < _ui64A; } );
		return (aIt != m_vFarRefs.end() && aIt->ui64From == _ui64From) ? &(*aIt) : nullptr;
	}

	/**
	 * Gets a stack height as text (the way the instruction set writes numbers, with a sign).
	 *
	 * \param _i64Stack The height.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmDocument::StackText( int64_t _i64Stack ) const {
		std::wstring wsRet;
		if ( !_i64Stack ) {
			wsRet.push_back( L'0' );
			return wsRet;
		}
		wsRet.push_back( _i64Stack < 0 ? wchar_t( 0x2212 ) : L'+' );
		AppendNumber( wsRet, _i64Stack < 0 ? uint64_t( -_i64Stack ) : uint64_t( _i64Stack ), 1 );
		return wsRet;
	}

	/**
	 * Gets the bytes of arguments a function removes from the stack when it returns (from its returns).
	 *
	 * \param _ui64Function The address of the function.
	 * \param _ui32Purge Receives the bytes.
	 * \return Returns true if the address is a function of the analysis.
	 **/
	bool CDisasmDocument::FunctionPurge( uint64_t _ui64Function, uint32_t &_ui32Purge ) const {
		_ui32Purge = 0;
		const uint32_t ui32Func = m_daAnalysis.FunctionStartingAt( _ui64Function );
		if ( ui32Func == CDisasmAnalysis::MX_AV_NO_FUNCTION || !m_upArch ) { return false; }
		try {
			auto aIt = m_mPurges.find( _ui64Function );
			if ( aIt != m_mPurges.end() ) {
				_ui32Purge = aIt->second;
				return true;
			}
			const CDisasmAnalysis::MX_FUNCTION & fFunc = m_daAnalysis.Functions()[ui32Func];
			uint64_t ui64Target = fFunc.ui64Start;
			uint32_t ui32Depth = 0;
			const CDisasmAnalysis::MX_FUNCTION * pfFunc = &fFunc;
			while ( pfFunc->ui8Thunk == CDisasmAnalysis::MX_TK_DIRECT && ui32Depth++ < 4 ) {
				ui64Target = pfFunc->ui64Thunk;
				const uint32_t ui32Next = m_daAnalysis.FunctionStartingAt( ui64Target );
				if ( ui32Next == CDisasmAnalysis::MX_AV_NO_FUNCTION ) { break; }
				pfFunc = &m_daAnalysis.Functions()[ui32Next];
			}
			const uint32_t ui32Owner = m_daAnalysis.FunctionStartingAt( pfFunc->ui64Start );
			uint32_t ui32Purge = 0;
			MX_DIS_INSTRUCTION diInstr;
			for ( uint64_t ui64Addr = pfFunc->ui64Start; ui64Addr < pfFunc->ui64End; ++ui64Addr ) {
				if ( !(m_daAnalysis.Flags( ui64Addr ) & CDisasmAnalysis::MX_F_CODE_START) || m_daAnalysis.FunctionAt( ui64Addr ) != ui32Owner ) { continue; }
				m_daAnalysis.Decode( m_upArch->Decoder(), ui64Addr, MX_DDL_INFO, diInstr );
				if ( diInstr.ui8Flow != MX_DFL_RETURN ) { continue; }
				for ( uint8_t I = 0; I < diInstr.ui8OperandCount && I < MX_DL_MAX_OPERANDS; ++I ) {
					if ( diInstr.oOperands[I].ui8Kind == MX_DOK_IMMEDIATE ) { ui32Purge = std::max<uint32_t>( ui32Purge, uint32_t( diInstr.oOperands[I].ui64Value & 0xFFFF ) ); }
				}
			}
			m_mPurges[_ui64Function] = ui32Purge;
			_ui32Purge = ui32Purge;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Finds the effect of a call on the mapper by running the function called with the values known at the call (twice, with the
	 *	unknown values filled differently; the effect is known only if both runs agree).
	 *
	 * \param _ui64Callee The function called.
	 * \param _vRegisters The registers at the call.
	 * \param _bBank The mapper, updated.
	 * \return Returns true if the effect is known.
	 **/
	bool CDisasmDocument::CallBankEffect( uint64_t _ui64Callee, const std::vector<CDisasmDataFlow::MX_VALUE> &_vRegisters, CDisasmDataFlow::MX_BANK &_bBank ) const {
		if ( !m_bMapper ) { return true; }
		if ( _ui64Callee == UINT64_MAX ) { return false; }
		if ( !std::binary_search( m_vBankers.begin(), m_vBankers.end(), _ui64Callee ) ) { return true; }
		if ( !m_upArch || !m_upArch->Lifter() || !m_upSource ) { return false; }
		try {
			const CLsLifter & llLifter = (*m_upArch->Lifter());
			const auto & vRegs = llLifter.Registers();
			const uint32_t ui32Viewed = m_upSource->Bank( m_sSpace );
			CDisasmDataFlow::MX_BANK bResults[2];
			for ( uint32_t R = 0; R < 2; ++R ) {
				const uint8_t ui8Fill = R ? 0xFF : 0x00;
				CBankEnvironment beEnv( (*this), ui8Fill, _bBank );
				CLsInterpreter liInterp( llLifter );
				std::vector<uint8_t> & vBytes = liInterp.Registers();
				std::fill( vBytes.begin(), vBytes.end(), ui8Fill );
				for ( size_t I = 0; I < vRegs.size() && I < _vRegisters.size(); ++I ) {
					const CLsCode::MX_REGISTER & rReg = vRegs[I];
					uint64_t ui64Value = 0;
					if ( _vRegisters[I].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { ui64Value = _vRegisters[I].ui64Value; }
					else if ( rReg.ui8Role == CLsCode::MX_RR_STACK_POINTER ) { ui64Value = 0xF0; }
					else { continue; }
					for ( uint32_t B = 0; B < rReg.ui32Size && B < 8 && rReg.ui64Offset + B < vBytes.size(); ++B ) { vBytes[size_t( rReg.ui64Offset + B )] = uint8_t( ui64Value >> (B * 8) ); }
				}
				uint64_t ui64Pc = _ui64Callee;
				int32_t i32Depth = 0;
				bool bDone = false;
				for ( uint32_t S = 0; S < 4096 && !bDone; ++S ) {
					if ( m_upSource->Switchable( m_sSpace, ui64Pc ) ) {
						const CDisasmDataFlow::MX_BANK & bNow = beEnv.Bank();
						if ( !bNow.bKnown || m_upSource->MapperBank( m_sSpace, bNow.ui64State ) != ui32Viewed ) { return false; }
					}
					CLsCode::MX_TRANSLATION tTrans;
					if ( !Lift( ui64Pc, tTrans ) ) { return false; }
					uint64_t ui64Next = 0;
					switch ( liInterp.Execute( tTrans, beEnv, ui64Next ) ) {
						case CLsInterpreter::MX_IR_NEXT : {}
						case CLsInterpreter::MX_IR_BRANCH : {
							ui64Pc = ui64Next;
							break;
						}
						case CLsInterpreter::MX_IR_CALL : {
							++i32Depth;
							ui64Pc = ui64Next;
							break;
						}
						case CLsInterpreter::MX_IR_RETURN : {
							if ( !i32Depth ) {
								bDone = true;
								break;
							}
							--i32Depth;
							ui64Pc = ui64Next;
							break;
						}
						default : { return false; }
					}
				}
				if ( !bDone || !beEnv.Bank().bKnown ) { return false; }
				bResults[R] = beEnv.Bank();
			}
			if ( !(bResults[0] == bResults[1]) ) { return false; }
			_bBank = bResults[0];
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Reads memory that does not change while the program runs (ROM), as seen with a state of the mapper.
	 *
	 * \param _ui64Address The address.
	 * \param _ui32Size The size, in bytes (1 to 8).
	 * \param _bBank The mapper.
	 * \param _ui64Value Receives the little-endian value.
	 * \return Returns false if the memory may change, depends on an unknown bank, or cannot be read.
	 **/
	bool CDisasmDocument::ReadConstant( uint64_t _ui64Address, uint32_t _ui32Size, const CDisasmDataFlow::MX_BANK &_bBank, uint64_t &_ui64Value ) const {
		if ( !_ui32Size || _ui32Size > 8 || m_daAnalysis.PointerBytes() > 2 ) { return false; }
		uint64_t ui64Value = 0;
		for ( uint32_t I = 0; I < _ui32Size; ++I ) {
			const uint64_t ui64Addr = _ui64Address + I;
			uint8_t ui8B = 0;
			if ( m_upSource && m_upSource->Switchable( m_sSpace, ui64Addr ) ) {
				if ( !m_bMapper || !_bBank.bKnown ) { return false; }
				const uint32_t ui32Bank = m_upSource->MapperBank( m_sSpace, _bBank.ui64State );
				if ( ui32Bank == m_upSource->BankAt( m_sSpace, ui64Addr ) ) {
					if ( !ReadByte( ui64Addr, ui8B ) ) { return false; }
				}
				else if ( m_upSource->ReadBank( m_sSpace, ui32Bank, ui64Addr, &ui8B, 1 ) != 1 ) { return false; }
			}
			else {
				if ( ui64Addr < m_sSpaceInfo.ui64TrustFirst || ui64Addr >= m_sSpaceInfo.ui64TrustEnd ) { return false; }
				if ( !ReadByte( ui64Addr, ui8B ) ) { return false; }
			}
			ui64Value |= uint64_t( ui8B ) << (I * 8);
		}
		_ui64Value = ui64Value;
		return true;
	}

	/**
	 * Makes the automatic names of strings.
	 **/
	void CDisasmDocument::NameStrings() {
		m_mStringNames.clear();
		m_mStringAddresses.clear();
		std::map<std::wstring, uint32_t> mUsed;
		auto fAdd = [&]( uint64_t _ui64Address, uint64_t _ui64Bytes, bool _bUtf16 ) {
			if ( m_mStringNames.count( _ui64Address ) ) { return; }
			std::wstring wsBase = StringName( StringLiteral( _ui64Address, _ui64Bytes, _bUtf16, MX_DL_NAME_CHARS * 2 ) );
			std::wstring wsName;
			if ( wsBase.empty() ) {
				wsName = m_swsPrefixes[10];
				AppendHex( wsName, _ui64Address, std::min<uint32_t>( AddressDigits(), 8 ) );
			}
			else {
				wsName = wsBase;
				uint32_t & ui32Count = mUsed[wsBase];
				if ( ui32Count ) {
					wsName.push_back( L'_' );
					wsName += std::to_wstring( ui32Count - 1 );
				}
				++ui32Count;
			}
			m_mStringNames[_ui64Address] = wsName;
			m_mStringAddresses[wsName] = _ui64Address;
		};
		for ( const auto & dDef : m_mData ) {
			if ( dDef.second.ui8Type != MX_DT_STRING && dDef.second.ui8Type != MX_DT_STRING16 ) { continue; }
			if ( dDef.first.ui32Space != m_sSpaceInfo.ui32Region || !m_sSpaceInfo.Contains( dDef.first.ui64Address ) ) { continue; }
			if ( KeyOf( dDef.first.ui64Address ).ui32Bank != dDef.first.ui32Bank ) { continue; }
			fAdd( dDef.first.ui64Address, uint64_t( dDef.second.ui32Count ) * DataTypeSize( dDef.second.ui8Type, 1 ), dDef.second.ui8Type == MX_DT_STRING16 );
		}
		for ( const auto & sString : m_daAnalysis.Strings() ) {
			fAdd( sString.ui64Address, sString.ui32Bytes, sString.ui8Encoding == CDisasmAnalysis::MX_SE_UTF16 );
		}
	}

	/**
	 * Makes a name for a string from its text ("aHelloWorld").
	 *
	 * \param _wsText The text.
	 * \return Returns the name, or an empty string if the text has no letters or digits.
	 **/
	std::wstring CDisasmDocument::StringName( const std::wstring &_wsText ) const {
		std::wstring wsRet = m_swsDataPrefixes[1];
		bool bNewWord = true, bAny = false;
		for ( size_t I = 0; I < _wsText.size() && wsRet.size() < MX_DL_NAME_CHARS + m_swsDataPrefixes[1].size(); ++I ) {
			wchar_t wcC = _wsText[I];
			if ( wcC == L'\\' && I + 1 < _wsText.size() ) {
				++I;
				bNewWord = true;
				continue;
			}
			const bool bAlnum = (wcC >= L'0' && wcC <= L'9') || (wcC >= L'A' && wcC <= L'Z') || (wcC >= L'a' && wcC <= L'z');
			if ( !bAlnum ) {
				bNewWord = true;
				continue;
			}
			if ( bNewWord && wcC >= L'a' && wcC <= L'z' ) { wcC = wchar_t( wcC - L'a' + L'A' ); }
			bNewWord = false;
			wsRet.push_back( wcC );
			bAny = true;
		}
		return bAny ? wsRet : std::wstring();
	}

	/**
	 * Gets the text of the characters of a string as they are written between quotes.
	 *
	 * \param _ui64Address The first byte.
	 * \param _ui64Bytes The number of bytes (a terminator at the end is left out).
	 * \param _bUtf16 True for UTF-16.
	 * \param _sMaxChars The most characters (an ellipsis follows if there are more).
	 * \return Returns the text.
	 **/
	std::wstring CDisasmDocument::StringLiteral( uint64_t _ui64Address, uint64_t _ui64Bytes, bool _bUtf16, size_t _sMaxChars ) const {
		std::wstring wsRet;
		size_t sChars = 0;
		const uint64_t ui64End = _ui64Address + _ui64Bytes;
		auto fHex = [&]( uint32_t _ui32V, uint32_t _ui32Digits ) {
			wsRet.push_back( L'\\' );
			wsRet.push_back( L'x' );
			AppendHex( wsRet, _ui32V, _ui32Digits );
		};
		for ( uint64_t ui64Addr = _ui64Address; ui64Addr < ui64End; ) {
			if ( sChars++ == _sMaxChars ) {
				wsRet.push_back( wchar_t( 0x2026 ) );
				break;
			}
			uint32_t ui32C = 0;
			uint8_t ui8A = 0, ui8B = 0;
			if ( !ReadByte( ui64Addr, ui8A ) ) { break; }
			if ( _bUtf16 ) {
				if ( ui64Addr + 1 >= ui64End || !ReadByte( ui64Addr + 1, ui8B ) ) { break; }
				ui32C = uint32_t( ui8A ) | (uint32_t( ui8B ) << 8);
				ui64Addr += 2;
				if ( ui32C >= 0xD800 && ui32C <= 0xDBFF && ui64Addr + 1 < ui64End ) {
					uint8_t ui8C = 0, ui8D = 0;
					if ( ReadByte( ui64Addr, ui8C ) && ReadByte( ui64Addr + 1, ui8D ) ) {
						const uint32_t ui32Lo = uint32_t( ui8C ) | (uint32_t( ui8D ) << 8);
						if ( ui32Lo >= 0xDC00 && ui32Lo <= 0xDFFF ) {
							ui32C = 0x10000 + ((ui32C - 0xD800) << 10) + (ui32Lo - 0xDC00);
							ui64Addr += 2;
						}
					}
				}
				if ( ui32C >= 0xD800 && ui32C <= 0xDFFF ) {
					fHex( ui32C, 4 );
					continue;
				}
			}
			else {
				++ui64Addr;
				ui32C = ui8A;
				if ( ui8A >= 0x80 ) {
					uint32_t ui32Len = 0;
					if ( ui8A >= 0xC2 && ui8A <= 0xDF ) { ui32Len = 2; ui32C = ui8A & 0x1F; }
					else if ( ui8A >= 0xE0 && ui8A <= 0xEF ) { ui32Len = 3; ui32C = ui8A & 0x0F; }
					else if ( ui8A >= 0xF0 && ui8A <= 0xF4 ) { ui32Len = 4; ui32C = ui8A & 0x07; }
					bool bOk = ui32Len != 0 && ui64Addr + (ui32Len - 1) <= ui64End;
					for ( uint32_t I = 1; I < ui32Len && bOk; ++I ) {
						bOk = ReadByte( ui64Addr + I - 1, ui8B ) && (ui8B & 0xC0) == 0x80;
						ui32C = (ui32C << 6) | (ui8B & 0x3F);
					}
					if ( !bOk || ui32C < 0x80 || (ui32C >= 0xD800 && ui32C <= 0xDFFF) || ui32C > 0x10FFFF ) {
						fHex( ui8A, 2 );
						continue;
					}
					ui64Addr += ui32Len - 1;
				}
			}
			if ( !ui32C && ui64Addr >= ui64End ) { break; }
			switch ( ui32C ) {
				case 0x00 : { wsRet.push_back( L'\\' ); wsRet.push_back( L'0' ); break; }
				case 0x09 : { wsRet.push_back( L'\\' ); wsRet.push_back( L't' ); break; }
				case 0x0A : { wsRet.push_back( L'\\' ); wsRet.push_back( L'n' ); break; }
				case 0x0D : { wsRet.push_back( L'\\' ); wsRet.push_back( L'r' ); break; }
				case 0x22 : {}
				case 0x5C : { wsRet.push_back( L'\\' ); wsRet.push_back( wchar_t( ui32C ) ); break; }
				default : {
					if ( ui32C < 0x20 || ui32C == 0x7F ) { fHex( ui32C, 2 ); }
					else if ( ui32C >= 0x10000 && sizeof( wchar_t ) == 2 ) {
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

	/**
	 * Gets the bytes a defined string takes, up to and including its terminator.
	 *
	 * \param _ui64Address The first byte.
	 * \param _bUtf16 True for UTF-16.
	 * \return Returns the number of characters, including the terminator (0 if no terminator is found).
	 **/
	uint32_t CDisasmDocument::StringLength( uint64_t _ui64Address, bool _bUtf16 ) const {
		const uint32_t ui32Unit = _bUtf16 ? 2 : 1;
		for ( uint32_t I = 0; I < MX_DL_STRING_CHARS; ++I ) {
			uint8_t ui8A = 1, ui8B = 0;
			if ( !ReadByte( _ui64Address + uint64_t( I ) * ui32Unit, ui8A ) ) { return 0; }
			if ( _bUtf16 && !ReadByte( _ui64Address + uint64_t( I ) * ui32Unit + 1, ui8B ) ) { return 0; }
			if ( !ui8A && !ui8B ) { return I + 1; }
		}
		return 0;
	}

	/**
	 * Appends one element of defined data to the operands of a line.
	 *
	 * \param _ltText The text of the line.
	 * \param _ui8Type The MX_DATA_TYPES value.
	 * \param _ui64Address The address of the element.
	 **/
	void CDisasmDocument::AppendElement( MX_LINE_TEXT &_ltText, uint8_t _ui8Type, uint64_t _ui64Address ) const {
		const uint32_t ui32Size = DataTypeSize( _ui8Type, m_daAnalysis.PointerBytes() );
		uint64_t ui64Value = 0;
		for ( uint32_t I = 0; I < ui32Size && I < 8; ++I ) {
			uint8_t ui8B = 0;
			ReadByte( _ui64Address + I, ui8B );
			ui64Value |= uint64_t( ui8B ) << (I * 8);
		}
		MX_DIS_TOKEN dtTok;
		dtTok.ui32Start = uint32_t( _ltText.wsOperands.size() );
		switch ( _ui8Type ) {
			case MX_DT_FLOAT : {
				float fValue;
				const uint32_t ui32Bits = uint32_t( ui64Value );
				std::memcpy( &fValue, &ui32Bits, sizeof( fValue ) );
				CDisasmFormatterBase::FormatFloat( fValue, _ltText.wsOperands );
				dtTok.ui8Kind = MX_DTK_FLOAT;
				break;
			}
			case MX_DT_DOUBLE : {
				double dValue;
				std::memcpy( &dValue, &ui64Value, sizeof( dValue ) );
				CDisasmFormatterBase::FormatFloat( dValue, _ltText.wsOperands );
				dtTok.ui8Kind = MX_DTK_FLOAT;
				break;
			}
			case MX_DT_POINTER : {
				CSecureWString swsName;
				int64_t i64Off = 0;
				const bool bNamed = AddressToSymbol( ui64Value, swsName, i64Off );
				_ltText.wsOperands += AddressName( ui64Value );
				dtTok.ui8Kind = bNamed ? uint8_t( MX_DTK_SYMBOL ) : uint8_t( MX_DTK_ADDRESS );
				if ( !_ltText.bTarget ) {
					_ltText.ui64Target = ui64Value;
					_ltText.bTarget = true;
				}
				break;
			}
			default : {
				AppendNumber( _ltText.wsOperands, ui64Value, ui32Size * 2 );
				dtTok.ui8Kind = MX_DTK_IMMEDIATE;
			}
		}
		dtTok.ui32Length = uint32_t( _ltText.wsOperands.size() ) - dtTok.ui32Start;
		_ltText.vTokens.push_back( dtTok );
	}

	/**
	 * Gets the name of the thunk function that starts at an address.
	 *
	 * \param _ui32Function The index of the function.
	 * \param _ui32Depth The number of thunks already followed.
	 * \param _swsName Receives the name.
	 * \return Returns true if the function is a thunk whose target has a name.
	 **/
	bool CDisasmDocument::ThunkName( uint32_t _ui32Function, uint32_t _ui32Depth, CSecureWString &_swsName ) const {
		if ( _ui32Depth > 4 || _ui32Function >= m_daAnalysis.Functions().size() ) { return false; }
		const CDisasmAnalysis::MX_FUNCTION & fFunc = m_daAnalysis.Functions()[_ui32Function];
		CSecureWString swsTarget;
		int64_t i64Off = 0;
		switch ( fFunc.ui8Thunk ) {
			case CDisasmAnalysis::MX_TK_DIRECT : {
				const uint32_t ui32Target = m_daAnalysis.FunctionStartingAt( fFunc.ui64Thunk );
				if ( ui32Target == _ui32Function ) { return false; }
				if ( ui32Target != CDisasmAnalysis::MX_AV_NO_FUNCTION && m_daAnalysis.Functions()[ui32Target].ui8Thunk != CDisasmAnalysis::MX_TK_NONE ) {
					const CSecureWString swsUser = UserLabel( fFunc.ui64Thunk );
					if ( !swsUser.empty() ) { swsTarget = swsUser; }
					else if ( !m_mSourceNames.count( fFunc.ui64Thunk ) ) {
						if ( !ThunkName( ui32Target, _ui32Depth + 1, swsTarget ) ) { return false; }
					}
					else { swsTarget = m_mSourceNames.find( fFunc.ui64Thunk )->second; }
				}
				else if ( !AddressToSymbol( fFunc.ui64Thunk, swsTarget, i64Off ) || i64Off ) { return false; }
				break;
			}
			case CDisasmAnalysis::MX_TK_POINTER : {
				auto aSrc = m_mSourceNames.find( fFunc.ui64Thunk );
				if ( aSrc == m_mSourceNames.end() ) { return false; }
				swsTarget = aSrc->second;
				if ( !m_vNoReturnMangled.empty() && swsTarget.size() > m_vNoReturnMangled[0].size() && swsTarget.compare( 0, m_vNoReturnMangled[0].size(), m_vNoReturnMangled[0] ) == 0 ) {
					swsTarget.erase( 0, m_vNoReturnMangled[0].size() );
				}
				break;
			}
			default : { return false; }
		}
		_swsName = m_swsDataPrefixes[0];
		_swsName += swsTarget;
		return true;
	}

	/**
	 * Gets the state of the mapper at the entry of a function (the bank being viewed if the function is in switchable memory).
	 *
	 * \param _ui64Entry The entry.
	 * \return Returns the state.
	 **/
	CDisasmDataFlow::MX_BANK CDisasmDocument::EntryBank( uint64_t _ui64Entry ) const {
		CDisasmDataFlow::MX_BANK bRet;
		if ( !m_bMapper || !m_upSource || !m_upSource->Switchable( m_sSpace, _ui64Entry ) ) { return bRet; }
		bRet.bKnown = m_upSource->MapperState( m_sSpace, m_upSource->BankAt( m_sSpace, _ui64Entry ), bRet.ui64State );
		return bRet;
	}

	/**
	 * Finds the functions that write to the mapper (or call functions that do).
	 **/
	void CDisasmDocument::FindBankers() {
		m_vBankers.clear();
		if ( !m_bMapper || !m_upSource ) { return; }
		const auto & vFuncs = m_daAnalysis.Functions();
		std::vector<uint8_t> vBanker( vFuncs.size(), 0 );
		for ( const auto & xRef : m_daAnalysis.Xrefs() ) {
			if ( xRef.ui8Kind != CDisasmAnalysis::MX_XK_WRITE && xRef.ui8Kind != CDisasmAnalysis::MX_XK_READ_WRITE ) { continue; }
			uint64_t ui64State = 0;
			bool bKnown = true;
			if ( !m_upSource->MapperWrite( m_sSpace, xRef.ui64To, 0, true, ui64State, bKnown ) ) { continue; }
			const uint32_t ui32F = m_daAnalysis.FunctionAt( xRef.ui64From );
			if ( ui32F < vBanker.size() ) { vBanker[ui32F] = 1; }
		}
		for ( uint32_t R = 0; R < 16; ++R ) {
			bool bChanged = false;
			for ( const auto & xRef : m_daAnalysis.Xrefs() ) {
				if ( xRef.ui8Kind != CDisasmAnalysis::MX_XK_CALL && xRef.ui8Kind != CDisasmAnalysis::MX_XK_TAIL_CALL ) { continue; }
				const uint32_t ui32To = m_daAnalysis.FunctionStartingAt( xRef.ui64To );
				if ( ui32To >= vBanker.size() || !vBanker[ui32To] ) { continue; }
				const uint32_t ui32From = m_daAnalysis.FunctionAt( xRef.ui64From );
				if ( ui32From < vBanker.size() && !vBanker[ui32From] ) {
					vBanker[ui32From] = 1;
					bChanged = true;
				}
			}
			if ( !bChanged ) { break; }
		}
		for ( size_t I = 0; I < vFuncs.size(); ++I ) {
			if ( vBanker[I] ) { m_vBankers.push_back( vFuncs[I].ui64Start ); }
		}
	}

	/**
	 * Runs the data flow of every function of a banked space and finds the calls and jumps that reach other banks, and the targets of
	 *	indirect jumps and calls that become known.
	 *
	 * \param _vNoFollow Receives the calls and jumps whose targets are in another bank.
	 * \param _vCode Receives the newly known targets that should be decoded, with the CDisasmAnalysis::MX_OVERRIDES value to give each.
	 **/
	void CDisasmDocument::FindFarRefs( std::vector<uint64_t> &_vNoFollow, std::vector<std::pair<uint64_t, uint8_t>> &_vCode ) {
		m_vFarRefs.clear();
		if ( !m_upArch || !m_upArch->Lifter() ) { return; }
		const uint32_t ui32Funcs = uint32_t( m_daAnalysis.Functions().size() );
		MX_DIS_INSTRUCTION diInstr;
		auto fFar = [&]( uint64_t _ui64From, uint64_t _ui64To, const CDisasmDataFlow::MX_BANK &_bBank ) {
			if ( !m_bMapper || !m_upSource->Switchable( m_sSpace, _ui64To ) ) { return false; }
			const uint32_t ui32Bank = FlowBank( _bBank );
			if ( ui32Bank == CDisasmSource::MX_SV_NO_BANK || ui32Bank == m_upSource->BankAt( m_sSpace, _ui64To ) ) { return false; }
			MX_FAR_REF frRef;
			frRef.ui64From = _ui64From;
			frRef.ui64To = _ui64To;
			frRef.ui32Bank = ui32Bank;
			m_vFarRefs.push_back( frRef );
			return true;
		};
		for ( uint32_t F = 0; F < ui32Funcs; ++F ) {
			const CDisasmDataFlow::MX_RESULT * prResult = FunctionFlow( F );
			if ( !prResult ) { continue; }
			for ( const auto & sStep : prResult->vSteps ) {
				m_daAnalysis.Decode( m_upArch->Decoder(), sStep.ui64Address, MX_DDL_INFO, diInstr );
				bool bFar = false;
				if ( diInstr.ui8Flow == MX_DFL_CALL || diInstr.ui8Flow == MX_DFL_JUMP || diInstr.ui8Flow == MX_DFL_JUMP_COND ) {
					for ( uint8_t I = 0; I < diInstr.ui8TargetCount && I < MX_DL_MAX_TARGETS && !bFar; ++I ) {
						if ( fFar( sStep.ui64Address, diInstr.ui64Targets[I], sStep.bBankAfter ) ) {
							_vNoFollow.push_back( sStep.ui64Address );
							bFar = true;
						}
					}
				}
				if ( bFar || sStep.ui8Target == CDisasmDataFlow::MX_TK_NONE ) { continue; }
				const uint64_t ui64T = sStep.ui64Target;
				if ( !m_sSpaceInfo.Contains( ui64T ) || !(m_daAnalysis.Flags( ui64T ) & CDisasmAnalysis::MX_F_READABLE) ) { continue; }
				if ( fFar( sStep.ui64Address, ui64T, sStep.bBankAfter ) ) { continue; }
				if ( m_daAnalysis.Flags( ui64T ) & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE | CDisasmAnalysis::MX_F_DATA) ) { continue; }
				_vCode.emplace_back( ui64T, sStep.ui8Target == CDisasmDataFlow::MX_TK_CALL ? uint8_t( CDisasmAnalysis::MX_O_FUNCTION ) : uint8_t( CDisasmAnalysis::MX_O_CODE ) );
			}
		}
		std::sort( m_vFarRefs.begin(), m_vFarRefs.end(), []( const MX_FAR_REF &_frL, const MX_FAR_REF &_frR ) { return _frL.ui64From < _frR.ui64From; } );
		m_vFarRefs.erase( std::unique( m_vFarRefs.begin(), m_vFarRefs.end(), []( const MX_FAR_REF &_frL, const MX_FAR_REF &_frR ) { return _frL.ui64From == _frR.ui64From; } ), m_vFarRefs.end() );
	}

	/**
	 * Gets the names in the space being viewed: the user's labels, the names the source knows, entry points, thunks, strings, and
	 *	hardware registers, and optionally every function.  Automatic names made from addresses (loc_1234) are left out.
	 *
	 * \param _vNames Receives the names, sorted by address.
	 * \param _bAllFunctions If true, functions with automatic names (sub_1234) are included.
	 **/
	void CDisasmDocument::Names( std::vector<MX_NAME> &_vNames, bool _bAllFunctions ) const {
		_vNames.clear();
		if ( !m_upSource ) { return; }
		try {
			std::map<uint64_t, uint8_t> mKinds;
			auto fAdd = [&]( uint64_t _ui64Address, uint8_t _ui8Kind ) { mKinds.emplace( _ui64Address, _ui8Kind ); };
			std::vector<std::pair<uint64_t, CSecureWString>> vLabels;
			UserLabels( vLabels );
			for ( const auto & pLabel : vLabels ) { fAdd( pLabel.first, MX_NK_LABEL ); }
			for ( const auto & sSym : m_vSourceSymbols ) {
				if ( sSym.swsName.empty() || sSym.ui8Kind == CDisasmSource::MX_SK_EXTERNAL || !m_sSpaceInfo.Contains( sSym.ui64Address ) ) { continue; }
				switch ( sSym.ui8Kind ) {
					case CDisasmSource::MX_SK_IMPORT : { fAdd( sSym.ui64Address, MX_NK_IMPORT ); break; }
					case CDisasmSource::MX_SK_DATA : { fAdd( sSym.ui64Address, MX_NK_DATA ); break; }
					case CDisasmSource::MX_SK_ENTRY : { fAdd( sSym.ui64Address, MX_NK_ENTRY ); break; }
					default : { fAdd( sSym.ui64Address, MX_NK_FUNCTION ); }
				}
			}
			for ( const auto & eEntry : m_daAnalysis.Entries() ) {
				if ( eEntry.ui8Kind < CDisasmAnalysis::MX_EK_OTHER ) { fAdd( eEntry.ui64Address, MX_NK_ENTRY ); }
			}
			for ( const auto & fFunc : m_daAnalysis.Functions() ) {
				fAdd( fFunc.ui64Start, fFunc.ui8Thunk != CDisasmAnalysis::MX_TK_NONE ? uint8_t( MX_NK_THUNK ) : uint8_t( MX_NK_FUNCTION ) );
			}
			for ( const auto & pString : m_mStringNames ) { fAdd( pString.first, MX_NK_STRING ); }
			if ( m_bHardware && (m_ui32Options & MX_O_HARDWARE_NAMES) ) {
				for ( size_t I = 0; I < m_vHardware.size(); ++I ) {
					if ( m_vHardware[I].empty() ) { continue; }
					fAdd( I < 8 ? 0x2000 + uint64_t( I ) : 0x4000 + uint64_t( I - 8 ), MX_NK_HARDWARE );
				}
			}
			_vNames.reserve( mKinds.size() );
			for ( const auto & pKind : mKinds ) {
				MX_NAME nName;
				int64_t i64Offset = 0;
				if ( !AddressToSymbol( pKind.first, nName.swsName, i64Offset ) || i64Offset || nName.swsName.empty() ) { continue; }
				nName.ui64Address = pKind.first;
				nName.ui8Kind = pKind.second;
				if ( nName.ui8Kind != MX_NK_LABEL && AutomaticName( nName.swsName, nName.ui64Address ) ) {
					if ( !_bAllFunctions || nName.ui8Kind != MX_NK_FUNCTION ) { continue; }
				}
				_vNames.push_back( std::move( nName ) );
			}
		}
		catch ( ... ) { _vNames.clear(); }
	}

	/**
	 * Determines whether a name is the automatic name of an address (sub_1234, loc_1234, byte_1234, and so on).
	 *
	 * \param _swsName The name.
	 * \param _ui64Address The address.
	 * \return Returns true if the name is made from the address.
	 **/
	bool CDisasmDocument::AutomaticName( const CSecureWString &_swsName, uint64_t _ui64Address ) const {
		try {
			std::wstring wsHex;
			AppendHex( wsHex, _ui64Address, std::min<uint32_t>( AddressDigits(), 8 ) );
			if ( _swsName.size() <= wsHex.size() || _swsName.compare( _swsName.size() - wsHex.size(), wsHex.size(), wsHex ) != 0 ) { return false; }
			const size_t sPrefix = _swsName.size() - wsHex.size();
			for ( const auto & swsPrefix : m_swsPrefixes ) {
				if ( swsPrefix.size() == sPrefix && _swsName.compare( 0, sPrefix, swsPrefix ) == 0 ) { return true; }
			}
		}
		catch ( ... ) {}
		return false;
	}

	/**
	 * Summarizes the space being viewed for an overview: divides the bytes of the snapshot into parts and finds what most of the
	 *	bytes of each part are.
	 *
	 * \param _sParts The number of parts (at most 65,536).
	 * \param _vClasses Receives an MX_OVERVIEW_CLASSES value for each part.
	 * \param _ui64First Receives the first address summarized.
	 * \param _ui64Size Receives the number of addresses summarized.
	 **/
	void CDisasmDocument::Overview( size_t _sParts, std::vector<uint8_t> &_vClasses, uint64_t &_ui64First, uint64_t &_ui64Size ) const {
		_vClasses.clear();
		_ui64First = m_daAnalysis.Size() ? m_daAnalysis.Base() : m_sSpaceInfo.ui64First;
		_ui64Size = m_daAnalysis.Size() ? m_daAnalysis.Size() : m_sSpaceInfo.ui64Size;
		_sParts = std::min<size_t>( _sParts, 65536 );
		if ( !_sParts || !m_upSource ) { return; }
		try {
			_vClasses.assign( _sParts, uint8_t( MX_OC_UNREADABLE ) );
			const std::vector<uint8_t> & vFlags = m_daAnalysis.FlagBytes();
			const uint64_t ui64Size = std::min<uint64_t>( m_daAnalysis.Size(), vFlags.size() );
			if ( !ui64Size ) { return; }
			const uint64_t ui64Base = m_daAnalysis.Base();
			const auto & vStrings = m_daAnalysis.Strings();
			const uint32_t ui32Ptr = std::max<uint32_t>( m_daAnalysis.PointerBytes(), 1 );
			std::vector<uint32_t> vCounts( _sParts * MX_OC_TOTAL, 0 );
			size_t sString = 0;
			bool bInFunction = false;
			uint32_t ui32PtrLeft = 0;
			uint32_t ui32DataLeft = 0;
			for ( uint64_t I = 0; I < ui64Size; ++I ) {
				const uint8_t ui8Flags = vFlags[size_t( I )];
				const uint64_t ui64Addr = ui64Base + I;
				uint8_t ui8Class;
				if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) ) {
					ui8Class = MX_OC_UNREADABLE;
					ui32PtrLeft = ui32DataLeft = 0;
				}
				else if ( ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE) ) {
					if ( ui8Flags & CDisasmAnalysis::MX_F_CODE_START ) { bInFunction = m_daAnalysis.FunctionAt( ui64Addr ) != CDisasmAnalysis::MX_AV_NO_FUNCTION; }
					ui8Class = bInFunction ? MX_OC_FUNCTION : MX_OC_CODE;
					ui32PtrLeft = ui32DataLeft = 0;
				}
				else {
					while ( sString < vStrings.size() && vStrings[sString].ui64Address + vStrings[sString].ui32Bytes <= ui64Addr ) { ++sString; }
					if ( ui8Flags & CDisasmAnalysis::MX_F_POINTER ) { ui32PtrLeft = ui32Ptr; }
					if ( ui8Flags & (CDisasmAnalysis::MX_F_LABEL | CDisasmAnalysis::MX_F_DATA) ) { ui32DataLeft = 4096; }
					if ( sString < vStrings.size() && vStrings[sString].ui64Address <= ui64Addr ) { ui8Class = MX_OC_STRING; }
					else if ( ui32PtrLeft ) { ui8Class = MX_OC_POINTER; }
					else if ( ui32DataLeft || (ui8Flags & CDisasmAnalysis::MX_F_DATA) ) { ui8Class = MX_OC_DATA; }
					else { ui8Class = MX_OC_UNEXPLORED; }
					if ( ui32PtrLeft ) { --ui32PtrLeft; }
					if ( ui32DataLeft ) { --ui32DataLeft; }
				}
				const size_t sPart = size_t( (I * uint64_t( _sParts )) / ui64Size );
				++vCounts[std::min( sPart, _sParts - 1 )*MX_OC_TOTAL+ui8Class];
			}
			for ( size_t I = 0; I < _sParts; ++I ) {
				uint8_t ui8Best = MX_OC_UNREADABLE;
				uint32_t ui32Best = 0;
				for ( uint8_t J = 0; J < MX_OC_TOTAL; ++J ) {
					const uint32_t ui32Count = vCounts[I*MX_OC_TOTAL+J];
					if ( ui32Count && ui32Count >= ui32Best ) {
						ui32Best = ui32Count;
						ui8Best = J;
					}
				}
				_vClasses[I] = ui8Best;
			}
		}
		catch ( ... ) { _vClasses.clear(); }
	}

	/**
	 * Gets the overview class of one byte.
	 *
	 * \param _ui64Address The address.
	 * \return Returns an MX_OVERVIEW_CLASSES value.
	 **/
	uint8_t CDisasmDocument::OverviewClass( uint64_t _ui64Address ) const {
		const uint8_t ui8Flags = m_daAnalysis.Flags( _ui64Address );
		if ( !(ui8Flags & CDisasmAnalysis::MX_F_READABLE) ) { return MX_OC_UNREADABLE; }
		if ( ui8Flags & (CDisasmAnalysis::MX_F_CODE_START | CDisasmAnalysis::MX_F_CODE) ) {
			return m_daAnalysis.FunctionAt( _ui64Address ) != CDisasmAnalysis::MX_AV_NO_FUNCTION ? uint8_t( MX_OC_FUNCTION ) : uint8_t( MX_OC_CODE );
		}
		if ( m_daAnalysis.StringAt( _ui64Address ) ) { return MX_OC_STRING; }
		const uint32_t ui32Ptr = std::max<uint32_t>( m_daAnalysis.PointerBytes(), 1 );
		for ( uint32_t I = 0; I < ui32Ptr && I <= _ui64Address; ++I ) {
			if ( m_daAnalysis.Flags( _ui64Address - I ) & CDisasmAnalysis::MX_F_POINTER ) { return MX_OC_POINTER; }
		}
		uint64_t ui64Start = 0;
		MX_DATA_DEF ddDef;
		if ( (ui8Flags & (CDisasmAnalysis::MX_F_DATA | CDisasmAnalysis::MX_F_LABEL)) || (!m_mData.empty() && DataDefAt( _ui64Address, ui64Start, ddDef )) ) { return MX_OC_DATA; }
		return MX_OC_UNEXPLORED;
	}

	/**
	 * Gets who calls whom in the space being viewed (found again when the document changes).
	 *
	 * \return Returns the calls.
	 **/
	const CDisasmCallGraph & CDisasmDocument::Calls() const {
		if ( m_ui64CallsRevision != m_ui64Revision || m_dcgCalls.Functions() != uint32_t( m_daAnalysis.Functions().size() ) ) {
			m_dcgCalls.Build( m_daAnalysis );
			m_ui64CallsRevision = m_ui64Revision;
		}
		return m_dcgCalls;
	}

	/**
	 * Determines whether every byte of a range can be changed.
	 *
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns true if Patch() can change the range.
	 **/
	bool CDisasmDocument::CanPatch( uint64_t _ui64Address, size_t _sSize ) const {
		if ( !m_upSource || !_sSize ) { return false; }
		switch ( PatchTarget() ) {
			case CDisasmSource::MX_PT_FILE : {
				for ( size_t I = 0; I < _sSize; ++I ) {
					uint64_t ui64Off = 0;
					if ( !m_upSource->FileOffset( m_sSpace, _ui64Address + I, ui64Off ) ) { return false; }
				}
				return true;
			}
			case CDisasmSource::MX_PT_MEMORY : { return m_sSpaceInfo.Contains( _ui64Address ) && m_sSpaceInfo.Contains( _ui64Address + _sSize - 1 ); }
			default : { return false; }
		}
	}

	/**
	 * Changes bytes of the space being viewed (in the source's copy of the file, or in live memory), records the change, and
	 *	analyzes again.
	 *
	 * \param _ui64Address The first address.
	 * \param _vBytes The new bytes.
	 * \param _swsText What was written (the instructions), for the list of changes.
	 * \return Returns an MX_PATCH_RESULTS value.
	 **/
	uint32_t CDisasmDocument::Patch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText ) {
		const uint32_t ui32Ret = ApplyPatch( _ui64Address, _vBytes, _swsText );
		if ( ui32Ret == MX_PR_OK || ui32Ret == MX_PR_WRITE_FAILED ) { RefreshPatched( _ui64Address, _vBytes.size() ); }
		return ui32Ret;
	}

	/**
	 * Shows bytes of the space being viewed that were just changed: small spaces are analyzed again, and in large ones only the
	 *	changed instructions are decoded again when that is enough (see CDisasmAnalysis::PatchCode()).
	 *
	 * \param _ui64Address The first address that changed.
	 * \param _sSize The number of bytes that changed.
	 **/
	void CDisasmDocument::RefreshPatched( uint64_t _ui64Address, size_t _sSize ) {
		std::vector<uint8_t> vBytes, vReadable;
		Snapshot( vBytes, vReadable );
		if ( m_bCode && m_upArch && m_sSpaceInfo.ui64Size > MX_DL_PATCH_REANALYZE && m_daAnalysis.PatchCode( m_upArch->Decoder(), vBytes, vReadable, _ui64Address, _sSize ) ) {
			BuildLines();
			m_bAnalysisStale = true;
			return;
		}
		Analyze( std::move( vBytes ), std::move( vReadable ) );
	}

	/**
	 * Changes bytes of the space being viewed and records the change, without analyzing again.
	 *
	 * \param _ui64Address The first address.
	 * \param _vBytes The new bytes.
	 * \param _swsText What was written.
	 * \return Returns an MX_PATCH_RESULTS value.
	 **/
	uint32_t CDisasmDocument::ApplyPatch( uint64_t _ui64Address, const std::vector<uint8_t> &_vBytes, const CSecureWString &_swsText ) {
		if ( !m_upSource || _vBytes.empty() || _vBytes.size() > 0x100000 ) { return MX_PR_NOT_PATCHABLE; }
		try {
			const uint8_t ui8Target = PatchTarget();
			if ( ui8Target == CDisasmSource::MX_PT_NONE || !CanPatch( _ui64Address, _vBytes.size() ) ) { return MX_PR_NOT_PATCHABLE; }
			if ( m_dpPatches.Patches().size() >= CDisasmPatches::MX_L_MAX_PATCHES ) { return MX_PR_TOO_MANY; }
			std::vector<uint8_t> vCur( _vBytes.size() );
			if ( m_upSource->Read( m_sSpace, _ui64Address, vCur.data(), vCur.size() ) != vCur.size() ) { return MX_PR_NOT_PATCHABLE; }
			if ( vCur == _vBytes ) { return MX_PR_NOTHING; }
			CDisasmPatches::MX_PATCH pBase;
			pBase.ui8Target = ui8Target;
			pBase.swsText = _swsText;
			pBase.ui32Region = m_sSpaceInfo.ui32Region;
			pBase.ui64SpaceFirst = m_sSpaceInfo.ui64First;
			pBase.ui32Bank = m_upSource->BankAt( m_sSpace, _ui64Address );
			if ( ui8Target == CDisasmSource::MX_PT_FILE ) {
				size_t sStart = 0;
				uint32_t ui32Ret = MX_PR_OK;
				while ( sStart < _vBytes.size() ) {
					uint64_t ui64Off = 0;
					m_upSource->FileOffset( m_sSpace, _ui64Address + sStart, ui64Off );
					size_t sEnd = sStart + 1;
					uint64_t ui64Next = 0;
					while ( sEnd < _vBytes.size() && m_upSource->FileOffset( m_sSpace, _ui64Address + sEnd, ui64Next ) && ui64Next == ui64Off + (sEnd - sStart) ) { ++sEnd; }
					CDisasmPatches::MX_PATCH pRun = pBase;
					pRun.ui64Address = _ui64Address + sStart;
					pRun.ui64Offset = ui64Off;
					pRun.vOriginal.assign( vCur.begin() + sStart, vCur.begin() + sEnd );
					pRun.vPatched.assign( _vBytes.begin() + sStart, _vBytes.begin() + sEnd );
					const size_t sWritten = m_upSource->PatchFile( ui64Off, pRun.vPatched.data(), pRun.vPatched.size() );
					if ( sWritten != pRun.vPatched.size() ) {
						pRun.vOriginal.resize( sWritten );
						pRun.vPatched.resize( sWritten );
						ui32Ret = MX_PR_WRITE_FAILED;
					}
					if ( !pRun.vPatched.empty() ) { m_dpPatches.Record( pRun ); }
					m_bPatchesSaved = false;
					if ( ui32Ret != MX_PR_OK ) { return ui32Ret; }
					sStart = sEnd;
				}
				return ui32Ret;
			}
			CDisasmPatches::MX_PATCH pMem = pBase;
			pMem.ui64Address = _ui64Address;
			const size_t sWritten = m_upSource->WriteMemory( m_sSpace, _ui64Address, _vBytes.data(), _vBytes.size() );
			if ( !sWritten ) { return MX_PR_NOT_PATCHABLE; }
			pMem.vOriginal.assign( vCur.begin(), vCur.begin() + sWritten );
			pMem.vPatched.assign( _vBytes.begin(), _vBytes.begin() + sWritten );
			m_dpPatches.Record( pMem );
			return sWritten == _vBytes.size() ? MX_PR_OK : MX_PR_WRITE_FAILED;
		}
		catch ( ... ) { return MX_PR_NOT_PATCHABLE; }
	}

	/**
	 * Finds the index of the space a change to memory belongs to.
	 *
	 * \param _pPatch The change.
	 * \return Returns the index of the space, or SIZE_MAX.
	 **/
	size_t CDisasmDocument::SpaceOf( const CDisasmPatches::MX_PATCH &_pPatch ) const {
		if ( !m_upSource ) { return SIZE_MAX; }
		if ( m_sSpaceInfo.ui32Region == _pPatch.ui32Region && m_sSpaceInfo.ui64First == _pPatch.ui64SpaceFirst ) { return m_sSpace; }
		CDisasmSource::MX_SPACE sSpace;
		for ( size_t I = 0; I < m_upSource->Spaces(); ++I ) {
			if ( m_upSource->Space( I, sSpace ) && sSpace.ui32Region == _pPatch.ui32Region && sSpace.ui64First == _pPatch.ui64SpaceFirst ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Puts back the bytes a change replaced.
	 *
	 * \param _ui32Id The ID of the change.
	 * \return Returns true if the bytes were put back.
	 **/
	bool CDisasmDocument::RevertPatch( uint32_t _ui32Id ) {
		const size_t sIdx = m_dpPatches.Find( _ui32Id );
		if ( sIdx == SIZE_MAX || !m_upSource ) { return false; }
		try {
			const CDisasmPatches::MX_PATCH pPatch = m_dpPatches.Patches()[sIdx];
			bool bOk = false;
			if ( pPatch.ui8Target == CDisasmSource::MX_PT_FILE ) {
				bOk = m_upSource->PatchFile( pPatch.ui64Offset, pPatch.vOriginal.data(), pPatch.vOriginal.size() ) == pPatch.vOriginal.size();
				m_bPatchesSaved = false;
			}
			else {
				const size_t sSpace = SpaceOf( pPatch );
				bOk = sSpace != SIZE_MAX && m_upSource->WriteMemory( sSpace, pPatch.ui64Address, pPatch.vOriginal.data(), pPatch.vOriginal.size() ) == pPatch.vOriginal.size();
			}
			if ( !bOk ) { return false; }
			m_dpPatches.Remove( _ui32Id );
			uint64_t ui64Addr = 0;
			if ( PatchAddress( pPatch, ui64Addr ) ) { RefreshPatched( ui64Addr, pPatch.vOriginal.size() ); }
			else { Reanalyze(); }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Puts back the bytes of every change.
	 *
	 * \return Returns the number of changes undone.
	 **/
	size_t CDisasmDocument::RevertAllPatches() {
		if ( !m_upSource ) { return 0; }
		size_t sDone = 0;
		try {
			std::vector<CDisasmPatches::MX_PATCH> vAll = m_dpPatches.Patches();
			for ( size_t I = vAll.size(); I-- > 0; ) {
				const CDisasmPatches::MX_PATCH & pPatch = vAll[I];
				bool bOk = false;
				if ( pPatch.ui8Target == CDisasmSource::MX_PT_FILE ) {
					bOk = m_upSource->PatchFile( pPatch.ui64Offset, pPatch.vOriginal.data(), pPatch.vOriginal.size() ) == pPatch.vOriginal.size();
					m_bPatchesSaved = false;
				}
				else {
					const size_t sSpace = SpaceOf( pPatch );
					bOk = sSpace != SIZE_MAX && m_upSource->WriteMemory( sSpace, pPatch.ui64Address, pPatch.vOriginal.data(), pPatch.vOriginal.size() ) == pPatch.vOriginal.size();
				}
				if ( bOk ) {
					m_dpPatches.Remove( pPatch.ui32Id );
					++sDone;
				}
			}
		}
		catch ( ... ) {}
		if ( sDone ) { Reanalyze(); }
		return sDone;
	}

	/**
	 * Determines whether any byte of a range of the space being viewed is changed.
	 *
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \return Returns true if a byte is changed.
	 **/
	bool CDisasmDocument::Patched( uint64_t _ui64Address, size_t _sSize ) const {
		if ( !m_upSource || m_dpPatches.Patches().empty() ) { return false; }
		CDisasmPatches::MX_PATCH pPlace;
		pPlace.ui8Target = PatchTarget();
		pPlace.ui32Region = m_sSpaceInfo.ui32Region;
		pPlace.ui64SpaceFirst = m_sSpaceInfo.ui64First;
		if ( pPlace.ui8Target == CDisasmSource::MX_PT_MEMORY ) { return m_dpPatches.Covers( pPlace, _ui64Address, _sSize ); }
		if ( pPlace.ui8Target != CDisasmSource::MX_PT_FILE ) { return false; }
		for ( size_t I = 0; I < _sSize && I < 64; ++I ) {
			uint64_t ui64Off = 0;
			if ( m_upSource->FileOffset( m_sSpace, _ui64Address + I, ui64Off ) && m_dpPatches.Covers( pPlace, ui64Off, 1 ) ) { return true; }
		}
		return false;
	}

	/**
	 * Gets where a change is seen in the space being viewed.
	 *
	 * \param _pPatch The change.
	 * \param _ui64Address Receives the address of its first byte.
	 * \return Returns true if the change is in the space being viewed.
	 **/
	bool CDisasmDocument::PatchAddress( const CDisasmPatches::MX_PATCH &_pPatch, uint64_t &_ui64Address ) const {
		if ( !m_upSource ) { return false; }
		if ( _pPatch.ui8Target == CDisasmSource::MX_PT_MEMORY ) {
			if ( _pPatch.ui32Region != m_sSpaceInfo.ui32Region || _pPatch.ui64SpaceFirst != m_sSpaceInfo.ui64First ) { return false; }
			_ui64Address = _pPatch.ui64Address;
			return true;
		}
		uint64_t ui64Off = 0;
		if ( m_sSpaceInfo.Contains( _pPatch.ui64Address ) && m_upSource->FileOffset( m_sSpace, _pPatch.ui64Address, ui64Off ) && ui64Off == _pPatch.ui64Offset ) {
			_ui64Address = _pPatch.ui64Address;
			return true;
		}
		if ( m_upSource->AddressOfOffset( m_sSpace, _pPatch.ui64Offset, _ui64Address ) ) { return true; }
		return false;
	}

	/**
	 * Assembles one instruction at an address of the space being viewed.  Names in the document can be used, and the encoding
	 *	already at the address is preferred when it is one of the results.
	 *
	 * \param _wsText The instruction.
	 * \param _ui64Address The address.
	 * \param _vModels Receives the encodings, the preferred one first.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if at least one encoding was made.
	 **/
	bool CDisasmDocument::Assemble( const std::wstring &_wsText, uint64_t _ui64Address, std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const {
		_vModels.clear();
		_daeError = MX_DIS_ASM_ERROR();
		const CAssemblerBase * pabAsm = m_upArch ? m_upArch->Assembler() : nullptr;
		if ( !pabAsm || !m_upSource ) {
			_daeError.ui32Code = MX_DAE_UNSUPPORTED;
			return false;
		}
		MX_DIS_CONTEXT dcContext;
		dcContext.ui64Address = _ui64Address;
		dcContext.ui32Architecture = pabAsm->Architecture();
		dcContext.ui32Mode = m_daAnalysis.ModeAt( _ui64Address );
		MX_DIS_ASM_OPTIONS daoOptions;
		daoOptions.ui32Accept = (m_ui32Options & MX_O_UNDOCUMENTED) ? uint32_t( MX_DAC_ALL ) : uint32_t( MX_DAC_ALL & ~(MX_DAC_UNDOCUMENTED | MX_DAC_UNSTABLE) );
		if ( !pabAsm->Assemble( _wsText, dcContext, daoOptions, this, _vModels, _daeError ) ) { return false; }
		uint8_t ui8Cur[MX_DL_MAX_BYTES];
		for ( size_t I = 0; I < _vModels.size(); ++I ) {
			const size_t sSize = _vModels[I].ui8Size;
			if ( !sSize || m_upSource->Read( m_sSpace, _ui64Address, ui8Cur, sSize ) != sSize || std::memcmp( ui8Cur, _vModels[I].ui8Code, sSize ) != 0 ) { continue; }
			for ( auto & damModel : _vModels ) { damModel.ui32Flags &= ~uint32_t( MX_DAF_PREFERRED ); }
			_vModels[I].ui32Flags |= MX_DAF_PREFERRED;
			std::rotate( _vModels.begin(), _vModels.begin() + I, _vModels.begin() + I + 1 );
			break;
		}
		return true;
	}

	/**
	 * Gets instructions that do nothing, to fill a space.
	 *
	 * \param _ui64Address The first address.
	 * \param _sSize The number of bytes.
	 * \param _vBytes Receives the bytes.
	 * \return Returns true if the instruction set can fill the space exactly.
	 **/
	bool CDisasmDocument::Filler( uint64_t _ui64Address, size_t _sSize, std::vector<uint8_t> &_vBytes ) const {
		_vBytes.clear();
		const CAssemblerBase * pabAsm = m_upArch ? m_upArch->Assembler() : nullptr;
		if ( !pabAsm ) { return false; }
		try {
			MX_DIS_CONTEXT dcContext;
			dcContext.ui64Address = _ui64Address;
			dcContext.ui32Architecture = pabAsm->Architecture();
			dcContext.ui32Mode = m_daAnalysis.ModeAt( _ui64Address );
			return pabAsm->Filler( _sSize, dcContext, _vBytes );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the file with every change, ready to save.  The checksum of a PE file that has one is recomputed.
	 *
	 * \param _vFile Receives the file.
	 * \param _bChecksum Receives true if a checksum was recomputed.
	 * \return Returns false if the source has no file.
	 **/
	bool CDisasmDocument::PatchedFile( std::vector<uint8_t> &_vFile, bool &_bChecksum ) const {
		_vFile.clear();
		_bChecksum = false;
		const std::vector<uint8_t> * pvImage = m_upSource ? m_upSource->FileImage() : nullptr;
		if ( !pvImage ) { return false; }
		try {
			_vFile = (*pvImage);
			_bChecksum = CDisasmPeSource::UpdateChecksum( _vFile );
			return true;
		}
		catch ( ... ) {
			_vFile.clear();
			return false;
		}
	}

	/**
	 * Writes the changes to the file as an IPS patch.
	 *
	 * \param _vIps Receives the patch.
	 * \return Returns false if there are no changes to the file or a change lies past 16 MiB.
	 **/
	bool CDisasmDocument::ExportIps( std::vector<uint8_t> &_vIps ) const {
		_vIps.clear();
		if ( !m_dpPatches.Count( CDisasmSource::MX_PT_FILE ) ) { return false; }
		return m_dpPatches.ToIps( m_upSource ? m_upSource->FileImage() : nullptr, _vIps );
	}

	/**
	 * Writes the changes in the space being viewed as an x64dbg .1337 patch (x86 only).
	 *
	 * \param _swsText Receives the patch.
	 * \return Returns the number of bytes in the patch.
	 **/
	size_t CDisasmDocument::Export1337( CSecureWString &_swsText ) const {
		_swsText.clear();
		if ( !m_upSource || !m_upArch ) { return 0; }
		const uint32_t ui32Arch = m_upArch->Architecture();
		if ( ui32Arch != MX_DA_X86_32 && ui32Arch != MX_DA_X86_64 ) { return 0; }
		try {
			std::vector<uint64_t> vRvas;
			for ( const auto & pPatch : m_dpPatches.Patches() ) {
				uint64_t ui64Addr = 0;
				if ( PatchAddress( pPatch, ui64Addr ) && ui64Addr >= m_sSpaceInfo.ui64First ) { vRvas.push_back( ui64Addr - m_sSpaceInfo.ui64First ); }
				else { vRvas.push_back( UINT64_MAX ); }
			}
			CSecureWString swsModule = m_upSource->Name();
			if ( PatchTarget() == CDisasmSource::MX_PT_MEMORY && !m_sSpaceInfo.swsName.empty() ) { swsModule = m_sSpaceInfo.swsName; }
			return m_dpPatches.To1337( swsModule, vRvas, ui32Arch == MX_DA_X86_64, _swsText );
		}
		catch ( ... ) {
			_swsText.clear();
			return 0;
		}
	}

	/**
	 * Applies an IPS patch to the file and records each record as a change.
	 *
	 * \param _vIps The patch.
	 * \param _sApplied Receives the number of records applied.
	 * \param _sSkipped Receives the number of records past the end of the file.
	 * \return Returns false if the patch is not valid or the source has no file.
	 **/
	bool CDisasmDocument::ImportIps( const std::vector<uint8_t> &_vIps, size_t &_sApplied, size_t &_sSkipped ) {
		_sApplied = 0;
		_sSkipped = 0;
		const std::vector<uint8_t> * pvImage = m_upSource ? m_upSource->FileImage() : nullptr;
		if ( !pvImage || PatchTarget() != CDisasmSource::MX_PT_FILE ) { return false; }
		try {
			std::vector<CDisasmPatches::MX_RECORD> vRecords;
			if ( !CDisasmPatches::FromIps( _vIps, vRecords ) ) { return false; }
			std::map<uint64_t, uint64_t> mReverse;
			bool bReverseBuilt = false;
			const CSecureWString swsText = _DEC_WS_F086C503_IPS_patch;
			for ( const auto & rRec : vRecords ) {
				const std::vector<uint8_t> & vFile = (*m_upSource->FileImage());
				if ( rRec.ui64Offset >= vFile.size() || rRec.vBytes.size() > vFile.size() - rRec.ui64Offset ) {
					++_sSkipped;
					continue;
				}
				CDisasmPatches::MX_PATCH pRec;
				pRec.ui8Target = CDisasmSource::MX_PT_FILE;
				pRec.swsText = swsText;
				pRec.ui64Offset = rRec.ui64Offset;
				pRec.vOriginal.assign( vFile.begin() + size_t( rRec.ui64Offset ), vFile.begin() + size_t( rRec.ui64Offset + rRec.vBytes.size() ) );
				pRec.vPatched = rRec.vBytes;
				pRec.ui64Address = UINT64_MAX;
				uint64_t ui64Addr = 0;
				if ( m_upSource->AddressOfOffset( m_sSpace, rRec.ui64Offset, ui64Addr ) ) { pRec.ui64Address = ui64Addr; }
				else {
					if ( !bReverseBuilt && m_sSpaceInfo.ui64Size && m_sSpaceInfo.ui64Size <= 0x100000 ) {
						for ( uint64_t A = 0; A < m_sSpaceInfo.ui64Size; ++A ) {
							uint64_t ui64Off = 0;
							if ( m_upSource->FileOffset( m_sSpace, m_sSpaceInfo.ui64First + A, ui64Off ) ) { mReverse.emplace( ui64Off, m_sSpaceInfo.ui64First + A ); }
						}
					}
					bReverseBuilt = true;
					auto aIt = mReverse.find( rRec.ui64Offset );
					if ( aIt != mReverse.end() ) { pRec.ui64Address = aIt->second; }
				}
				if ( m_upSource->PatchFile( rRec.ui64Offset, rRec.vBytes.data(), rRec.vBytes.size() ) != rRec.vBytes.size() ) {
					m_upSource->PatchFile( rRec.ui64Offset, pRec.vOriginal.data(), pRec.vOriginal.size() );
					++_sSkipped;
					continue;
				}
				m_dpPatches.Record( pRec );
				++_sApplied;
			}
			if ( _sApplied ) {
				m_bPatchesSaved = false;
				Reanalyze();
			}
			return true;
		}
		catch ( ... ) {
			Reanalyze();
			return false;
		}
	}

	/**
	 * Applies an x64dbg .1337 patch to the space being viewed.  Bytes whose old value does not match are left alone.
	 *
	 * \param _swsText The patch.
	 * \param _sApplied Receives the number of bytes changed.
	 * \param _sMismatched Receives the number of bytes whose old value did not match (or that could not be changed).
	 * \return Returns false if the patch is not valid.
	 **/
	bool CDisasmDocument::Import1337( const CSecureWString &_swsText, size_t &_sApplied, size_t &_sMismatched ) {
		_sApplied = 0;
		_sMismatched = 0;
		if ( !m_upSource || PatchTarget() == CDisasmSource::MX_PT_NONE ) { return false; }
		try {
			CSecureWString swsModule;
			std::vector<CDisasmPatches::MX_RECORD> vRecords;
			if ( !CDisasmPatches::From1337( _swsText, swsModule, vRecords ) ) { return false; }
			const CSecureWString swsText = _DEC_WS_06A1F360_x64dbg_patch;
			for ( const auto & rRec : vRecords ) {
				const uint64_t ui64Base = m_sSpaceInfo.ui64First + rRec.ui64Offset;
				size_t sI = 0;
				while ( sI < rRec.vBytes.size() ) {
					uint8_t ui8Cur = 0;
					if ( m_upSource->Read( m_sSpace, ui64Base + sI, &ui8Cur, 1 ) != 1 || ui8Cur != rRec.vOld[sI] ) {
						++_sMismatched;
						++sI;
						continue;
					}
					size_t sEnd = sI + 1;
					while ( sEnd < rRec.vBytes.size() && m_upSource->Read( m_sSpace, ui64Base + sEnd, &ui8Cur, 1 ) == 1 && ui8Cur == rRec.vOld[sEnd] ) { ++sEnd; }
					const std::vector<uint8_t> vRun( rRec.vBytes.begin() + sI, rRec.vBytes.begin() + sEnd );
					const uint32_t ui32Ret = ApplyPatch( ui64Base + sI, vRun, swsText );
					if ( ui32Ret == MX_PR_OK || ui32Ret == MX_PR_NOTHING ) { _sApplied += vRun.size(); }
					else { _sMismatched += vRun.size(); }
					sI = sEnd;
				}
			}
			if ( _sApplied ) { Reanalyze(); }
			return true;
		}
		catch ( ... ) {
			Reanalyze();
			return false;
		}
	}

}	// namespace mx
