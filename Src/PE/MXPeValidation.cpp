#include "MXPeValidation.h"

#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <chrono>

namespace mx {

	namespace {

		typedef CPeValidation											V;

		std::wstring													CsvField( const std::wstring &_wsText ) {
			bool bQuote = false;
			for ( wchar_t wcC : _wsText ) { bQuote = bQuote || wcC == L',' || wcC == L'"' || wcC == L'\n' || wcC == L'\r'; }
			if ( !bQuote ) { return _wsText; }
			std::wstring wsRet( 1, L'"' );
			for ( wchar_t wcC : _wsText ) {
				if ( wcC == L'"' ) { wsRet.push_back( L'"' ); }
				wsRet.push_back( wcC );
			}
			wsRet.push_back( L'"' );
			return wsRet;
		}

		std::wstring													JsonString( const std::wstring &_wsText ) {
			std::wstring wsRet( 1, L'"' );
			for ( wchar_t wcC : _wsText ) {
				if ( wcC == L'"' || wcC == L'\\' ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( wcC );
				}
				else if ( wcC == L'\n' ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( L'n' );
				}
				else if ( wcC == L'\r' ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( L'r' );
				}
				else if ( wcC == L'\t' ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( L't' );
				}
				else if ( wcC < 0x20 ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( L'u' );
					wsRet += V::Hex( uint64_t( wcC ), 4 ).substr( 2 );
				}
				else { wsRet.push_back( wcC ); }
			}
			wsRet.push_back( L'"' );
			return wsRet;
		}

		void															Line( std::wstring &_wsText, const std::wstring &_wsLine ) {
			_wsText += _wsLine;
			_wsText.push_back( L'\r' );
			_wsText.push_back( L'\n' );
		}

	}	// namespace

	// == Functions.
	/**
	 * Validates a file.
	 *
	 * \param _poPe The file.
	 * \param _oOptions The options.
	 * \param _abCancel Set to true (from any thread) to stop.
	 * \param _aui32Progress Receives the progress (0 to 1000).
	 * \param _rReport Receives the report.
	 * \return Returns true if the run finished.
	 **/
	bool CPeValidation::Run( const CPeObject &_poPe, const MX_OPTIONS &_oOptions, const std::atomic<bool> &_abCancel,
		std::atomic<uint32_t> &_aui32Progress, MX_REPORT &_rReport ) {
		_rReport = MX_REPORT();
		_rReport.ui8Profile = _oOptions.ui8Profile;
		_rReport.wsFile = _poPe.GetPath();
		_rReport.ui64FileSize = _poPe.FileSize();
		CPeValidation vVal;
		vVal.m_ppoPe = &_poPe;
		vVal.m_poOptions = &_oOptions;
		vVal.m_pabCancel = &_abCancel;
		vVal.m_prReport = &_rReport;
		vVal.m_vDirBlocked.assign( 16, 0 );
		vVal.m_vDirWhy.assign( 16, std::wstring() );
		struct MX_STAGE {
			void ( CPeValidation::* pfFunc )();
			uint32_t													ui32End;
		};
		const MX_STAGE sStages[] = {
			{ &CPeValidation::CheckHeaders, 40 },
			{ &CPeValidation::CheckSections, 70 },
			{ &CPeValidation::CheckLayout, 100 },
			{ &CPeValidation::CheckImports, 130 },
			{ &CPeValidation::CheckExports, 150 },
			{ &CPeValidation::CheckResources, 200 },
			{ &CPeValidation::CheckDirectories, 330 },
			{ &CPeValidation::CheckMetadata, 380 },
			{ &CPeValidation::CheckSignatures, 600 },
			{ &CPeValidation::CheckDependencies, 760 },
		};
		try {
			for ( const auto & aStage : sStages ) {
				if ( vVal.Cancelled() ) { break; }
				(vVal.*(aStage.pfFunc))();
				_aui32Progress = aStage.ui32End;
			}
			if ( !vVal.Cancelled() ) { vVal.CheckEntropy( _aui32Progress, 760, 1000 ); }
		}
		catch ( ... ) {
			vVal.m_sRule = SIZE_MAX;
			MX_RESULT rRes;
			rRes.ui32Rule = Key( MX_C_LAYOUT, 999 );
			rRes.ui8Status = MX_S_ERROR;
			rRes.wsFinding = _DEC_WS_D4F2FD18_Validation_stopped_because_of_an_internal_error_or_a_lack_of_memory;
			rRes.wsExplanation = _DEC_WS_DB7A5390_The_remaining_checks_were_not_run___The_results_above_this_point_are_valid_;
			_rReport.vResults.push_back( rRes );
		}
		_rReport.bCancelled = vVal.Cancelled();
		_rReport.bComplete = !_rReport.bCancelled;
		_rReport.i64Time = int64_t( std::chrono::duration_cast<std::chrono::seconds>( std::chrono::system_clock::now().time_since_epoch() ).count() );
		for ( const auto & aRes : _rReport.vResults ) { ++_rReport.sCounts[std::min<uint8_t>( aRes.ui8Status, MX_S_TOTAL - 1 )]; }
		_aui32Progress = 1000;
		return _rReport.bComplete;
	}

	/**
	 * Starts a rule.
	 *
	 * \param _ui8Category The category.
	 * \param _ui16Number The number.
	 * \param _ui8Profile The least profile that runs the rule.
	 * \param _wsTitle The name of the check.
	 * \return Returns true if the rule should be evaluated; otherwise a Not evaluated result was added.
	 **/
	bool CPeValidation::Begin( uint8_t _ui8Category, uint16_t _ui16Number, uint8_t _ui8Profile, const std::wstring &_wsTitle ) {
		MX_RULE_INFO riInfo;
		riInfo.ui32Rule = Key( _ui8Category, _ui16Number );
		riInfo.wsTitle = _wsTitle;
		riInfo.ui8Profile = _ui8Profile;
		riInfo.ui8Worst = MX_S_PASSED;
		m_prReport->vRules.push_back( riInfo );
		m_sRule = m_prReport->vRules.size() - 1;
		m_sRuleResults = 0;
		m_sRuleFirst = m_prReport->vResults.size();
		if ( _ui8Profile > m_poOptions->ui8Profile ) {
			MX_RESULT & rRes = Add( MX_S_NOT_APPLICABLE, _wsTitle + _DEC_WS_976AD6F9___not_part_of_the_ + ProfileName( m_poOptions->ui8Profile ) + _DEC_WS_806FC84E__profile, MX_PG_NONE );
			rRes.wsExplanation = _DEC_WS_10BF0F80_This_check_belongs_to_the_ + ProfileName( _ui8Profile ) + _DEC_WS_01544E96__profile__which_is_more_thorough_than_the_profile_that_was_run_;
			rRes.wsAction = _DEC_WS_A9091FC6_Choose_the_ + ProfileName( _ui8Profile ) + _DEC_WS_AF493ED6__profile_and_run_validation_again_to_evaluate_it_;
			m_sRule = SIZE_MAX;
			return false;
		}
		return true;
	}

	/**
	 * Adds a result to the current rule.
	 *
	 * \param _ui8Status The status.
	 * \param _wsFinding The finding.
	 * \param _ui8Page The related page.
	 * \return Returns the result, valid until the next result is added.
	 **/
	CPeValidation::MX_RESULT & CPeValidation::Add( uint8_t _ui8Status, const std::wstring &_wsFinding, uint8_t _ui8Page ) {
		MX_RESULT rRes;
		rRes.ui32Rule = m_prReport->vRules.size() ? m_prReport->vRules.back().ui32Rule : 0;
		rRes.ui8Status = _ui8Status;
		rRes.wsFinding = _wsFinding;
		rRes.ui8Page = _ui8Page;
		if ( m_prReport->vRules.size() ) {
			MX_RULE_INFO & riInfo = m_prReport->vRules.back();
			riInfo.ui8Worst = std::min( riInfo.ui8Worst, _ui8Status );
		}
		++m_sRuleResults;
		if ( m_sRuleResults > 200 && _ui8Status <= MX_S_INFO ) {
			if ( m_sRuleResults == 201 ) {
				rRes.ui8Status = MX_S_INFO;
				rRes.wsFinding = _DEC_WS_24CE01DA_More_results_of_this_check_were_omitted__only_the_first_200_are_listed_;
				m_prReport->vResults.push_back( rRes );
				return m_prReport->vResults.back();
			}
			static thread_local MX_RESULT s_rDiscard;
			s_rDiscard = rRes;
			return s_rDiscard;
		}
		m_prReport->vResults.push_back( rRes );
		return m_prReport->vResults.back();
	}

	/**
	 * Finishes the current rule, adding a Passed result if it produced none.
	 *
	 * \param _wsPassed The text of the Passed result.
	 * \param _ui8Page The related page.
	 **/
	void CPeValidation::End( const std::wstring &_wsPassed, uint8_t _ui8Page ) {
		if ( m_prReport->vResults.size() == m_sRuleFirst ) { Add( MX_S_PASSED, _wsPassed, _ui8Page ); }
		m_sRule = SIZE_MAX;
	}

	/**
	 * Finishes the current rule as Not applicable.
	 *
	 * \param _wsWhy Why the rule does not apply.
	 * \param _ui8Page The related page.
	 **/
	void CPeValidation::NotApplicable( const std::wstring &_wsWhy, uint8_t _ui8Page ) {
		if ( m_prReport->vResults.size() == m_sRuleFirst ) {
			MX_RESULT & rRes = Add( MX_S_NOT_APPLICABLE, _wsWhy, _ui8Page );
			rRes.wsExplanation = _DEC_WS_3A858408_The_structure_this_check_examines_is_not_present_in_the_file_;
		}
		m_sRule = SIZE_MAX;
	}

	/**
	 * Finishes the current rule as Not evaluated because of a prerequisite.
	 *
	 * \param _ui32Prereq The rule that prevented the evaluation (0 for none).
	 * \param _wsWhy Why the rule could not be evaluated.
	 * \param _ui8Page The related page.
	 **/
	void CPeValidation::NotEvaluated( uint32_t _ui32Prereq, const std::wstring &_wsWhy, uint8_t _ui8Page ) {
		MX_RESULT & rRes = Add( MX_S_NOT_EVALUATED, _wsWhy, _ui8Page );
		rRes.ui32Prereq = _ui32Prereq;
		rRes.wsExplanation = _ui32Prereq ? _DEC_WS_23F52F68_A_prerequisite_check__ + RuleId( _ui32Prereq ) + _DEC_WS_969BC035___failed__so_this_check_could_not_be_performed_reliably___It_is_not_reported_as_passed_ :
			std::wstring( _DEC_WS_92135CA1_The_information_this_check_needs_is_not_available_ );
		if ( _ui32Prereq ) { rRes.wsAction = _DEC_WS_3F133410_Resolve_ + RuleId( _ui32Prereq ) + _DEC_WS_47A28D90__first__then_run_validation_again_; }
		m_sRule = SIZE_MAX;
	}

	/**
	 * Adds a whole rule from a check of another engine.
	 **/
	void CPeValidation::FromCheck( uint8_t _ui8Category, uint16_t _ui16Number, uint8_t _ui8Profile, const std::wstring &_wsTitle, uint32_t _ui32Result,
		size_t _sCount, const std::wstring &_wsDetails, bool _bOffset, uint64_t _ui64Offset, uint64_t _ui64Length, uint8_t _ui8Page ) {
		if ( !Begin( _ui8Category, _ui16Number, _ui8Profile, _wsTitle ) ) { return; }
		if ( _ui32Result >= 4 ) {
			NotApplicable( _wsTitle + _DEC_WS_2EE99F7C___nothing_to_check, _ui8Page );
			if ( _wsDetails.size() ) { m_prReport->vResults.back().wsExplanation = _wsDetails; }
			return;
		}
		static const uint8_t s_ui8Map[4] = { MX_S_PASSED, MX_S_INFO, MX_S_WARNING, MX_S_ERROR };
		const uint8_t ui8Status = s_ui8Map[_ui32Result];
		std::wstring wsFinding = _wsTitle;
		if ( ui8Status == MX_S_PASSED ) { wsFinding += _DEC_WS_6C8A19A4___passed; }
		else if ( _sCount ) { wsFinding += _DEC_WS_5F1EEC4E___ + Dec( _sCount ) + (_sCount == 1 ? _DEC_WS_D6DFAE89__problem : _DEC_WS_8FBC2B21__problems); }
		MX_RESULT & rRes = Add( ui8Status, wsFinding, _ui8Page );
		rRes.wsField = _wsTitle;
		rRes.bOffset = _bOffset;
		rRes.ui64Offset = _ui64Offset;
		rRes.ui64Length = _ui64Length;
		rRes.wsObserved = _wsDetails;
		rRes.wsExplanation = _wsDetails.size() ? _wsDetails : std::wstring( _DEC_WS_B662834C_The_check_completed_without_problems_ );
		if ( ui8Status <= MX_S_WARNING ) { rRes.wsAction = _DEC_WS_E0BE79FD_Open_the_ + PageName( _ui8Page ) + _DEC_WS_0D15619A__page_for_the_affected_entries__it_lists_each_problem_individually_; }
		m_sRule = SIZE_MAX;
	}

	/**
	 * Adds every rule of a category as Not evaluated because of a prerequisite.
	 **/
	void CPeValidation::BlockAll( uint8_t _ui8Category, const std::vector<std::pair<uint16_t, std::wstring>> &_vRules, uint32_t _ui32Prereq,
		const std::wstring &_wsWhy, uint8_t _ui8Page ) {
		for ( const auto & aRule : _vRules ) {
			if ( !Begin( _ui8Category, aRule.first, MX_P_STRUCTURAL, aRule.second ) ) { continue; }
			NotEvaluated( _ui32Prereq, aRule.second + _DEC_WS_5F1EEC4E___ + _wsWhy, _ui8Page );
		}
	}

	/**
	 * Gets the file offset of a field of the optional header.
	 **/
	uint64_t CPeValidation::OptOffset( uint32_t _ui32Pe32, uint32_t _ui32Pe64 ) const {
		return uint64_t( m_ppoPe->WinHeaderOffset() ) + (m_ppoPe->Is64() ? _ui32Pe64 : _ui32Pe32);
	}

	/**
	 * Gets the file offset of a field of a section header.
	 **/
	uint64_t CPeValidation::SectionField( size_t _sSection, uint32_t _ui32Field ) const {
		return uint64_t( m_ppoPe->SectionsOffset() ) + uint64_t( _sSection ) * 40 + _ui32Field;
	}

	/**
	 * Gets the name of a section.
	 **/
	std::wstring CPeValidation::SectionName( size_t _sSection ) const {
		const std::string sName = m_ppoPe->SectionName( _sSection );
		std::wstring wsRet;
		for ( char cC : sName ) {
			const uint8_t ui8C = uint8_t( cC );
			wsRet.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : L'?' );
		}
		if ( wsRet.empty() ) { wsRet = _DEC_WS_D9F443D6_section_ + std::to_wstring( _sSection + 1 ); }
		return wsRet;
	}

	/**
	 * Finds the section that contains an RVA.
	 **/
	size_t CPeValidation::SectionOfRva( uint64_t _ui64Rva ) const {
		const auto & vSections = m_ppoPe->Sections();
		const uint64_t ui64Align = std::max<uint32_t>( m_ppoPe->SectionAlignment(), 1 );
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			const uint64_t ui64Size = std::max<uint64_t>( vSections[I].Misc.VirtualSize ? vSections[I].Misc.VirtualSize : vSections[I].SizeOfRawData, 0 );
			const uint64_t ui64Aligned = (ui64Size + ui64Align - 1) / ui64Align * ui64Align;
			if ( _ui64Rva >= vSections[I].VirtualAddress && _ui64Rva < uint64_t( vSections[I].VirtualAddress ) + ui64Aligned ) { return I; }
		}
		return SIZE_MAX;
	}

	/**
	 * Determines whether an RVA range lies within the image and within one section or the headers.
	 **/
	bool CPeValidation::RangeMapped( uint64_t _ui64Rva, uint64_t _ui64Size ) const {
		if ( _ui64Rva + _ui64Size > m_ppoPe->SizeOfImage() ) { return false; }
		if ( _ui64Rva + _ui64Size <= m_ppoPe->SizeOfHeaders() ) { return true; }
		const size_t sSect = SectionOfRva( _ui64Rva );
		if ( sSect == SIZE_MAX ) { return false; }
		if ( !_ui64Size ) { return true; }
		return SectionOfRva( _ui64Rva + _ui64Size - 1 ) == sSect;
	}

	/**
	 * Determines whether an RVA range is backed by bytes of the file.
	 **/
	bool CPeValidation::RangeInFile( uint64_t _ui64Rva, uint64_t _ui64Size ) const {
		uint64_t ui64A = 0, ui64B = 0;
		if ( !m_ppoPe->RvaToFileOffset( _ui64Rva, ui64A ) ) { return false; }
		if ( !_ui64Size ) { return true; }
		if ( !m_ppoPe->RvaToFileOffset( _ui64Rva + _ui64Size - 1, ui64B ) ) { return false; }
		return ui64B >= ui64A && ui64B - ui64A == _ui64Size - 1;
	}

	/**
	 * Determines whether a data directory can be used, recording why not.
	 **/
	bool CPeValidation::DirBlocked( uint32_t _ui32Dir, uint32_t &_ui32Prereq, std::wstring &_wsWhy ) const {
		if ( _ui32Dir >= m_vDirBlocked.size() || !m_vDirBlocked[_ui32Dir] ) { return false; }
		_ui32Prereq = m_vDirBlocked[_ui32Dir];
		_wsWhy = m_vDirWhy[_ui32Dir];
		return true;
	}

	/**
	 * Gets the file offset of a data directory's data.
	 **/
	bool CPeValidation::DirOffset( uint32_t _ui32Dir, uint64_t &_ui64Offset ) const {
		const auto & vDirs = m_ppoPe->DataDirectory();
		if ( _ui32Dir >= vDirs.size() || !vDirs[_ui32Dir].VirtualAddress ) { return false; }
		if ( _ui32Dir == MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			_ui64Offset = vDirs[_ui32Dir].VirtualAddress;
			return _ui64Offset < m_ppoPe->FileSize();
		}
		return m_ppoPe->RvaToFileOffset( vDirs[_ui32Dir].VirtualAddress, _ui64Offset );
	}

	/**
	 * Reads bytes at an RVA.
	 **/
	bool CPeValidation::ReadRva( uint64_t _ui64Rva, void * _pvDst, uint32_t _ui32Size ) const {
		uint64_t ui64Off = 0;
		if ( !RangeInFile( _ui64Rva, _ui32Size ) || !m_ppoPe->RvaToFileOffset( _ui64Rva, ui64Off ) ) { return false; }
		return m_ppoPe->ReadFileBytes( ui64Off, _pvDst, _ui32Size );
	}

	/**
	 * Gets the identifier of a rule (for example "SEC-004").
	 **/
	std::wstring CPeValidation::RuleId( uint32_t _ui32Rule ) {
		const uint8_t ui8Cat = RuleCategory( _ui32Rule );
		const std::wstring wsPrefixes = _DEC_WS_3CD16B75_HDRSECIMPEXPDEPRESRELEXCTLSLCFDBGSIGENTLAYNETRCH;
		std::wstring wsRet = ui8Cat < MX_C_TOTAL && size_t( ui8Cat ) * 3 + 3 <= wsPrefixes.size() ? wsPrefixes.substr( size_t( ui8Cat ) * 3, 3 ) : std::wstring( _DEC_WS_1AC2CFDA_UNK );
		std::wstring wsNum = std::to_wstring( _ui32Rule & 0xFFFF );
		while ( wsNum.size() < 3 ) { wsNum.insert( wsNum.begin(), L'0' ); }
		return wsRet + std::wstring( 1, L'-' ) + wsNum;
	}

	/**
	 * Gets the name of a category.
	 **/
	std::wstring CPeValidation::CategoryName( uint8_t _ui8Category ) {
		switch ( _ui8Category ) {
			case MX_C_HEADERS : { return _DEC_WS_38BE7619_Headers; }
			case MX_C_SECTIONS : { return _DEC_WS_D2E021CE_Sections; }
			case MX_C_IMPORTS : { return _DEC_WS_B728D480_Imports; }
			case MX_C_EXPORTS : { return _DEC_WS_23932DDC_Exports; }
			case MX_C_DEPENDENCIES : { return _DEC_WS_F23EAB75_Dependencies; }
			case MX_C_RESOURCES : { return _DEC_WS_6D97690D_Resources; }
			case MX_C_RELOCATIONS : { return _DEC_WS_8D744429_Relocations; }
			case MX_C_EXCEPTIONS : { return _DEC_WS_213551C2_Exception_Table; }
			case MX_C_TLS : { return _DEC_WS_3A5A5F39_TLS; }
			case MX_C_LOAD_CONFIG : { return _DEC_WS_25D9ECEA_Load_Config; }
			case MX_C_DEBUG : { return _DEC_WS_AD6468A3_Debug; }
			case MX_C_SIGNATURES : { return _DEC_WS_552635DC_Signatures; }
			case MX_C_ENTROPY : { return _DEC_WS_31A8F9E1_Entropy; }
			case MX_C_LAYOUT : { return _DEC_WS_193D677E_File_Layout; }
			case MX_C_DOTNET : { return _DEC_WS_FAA58976__NET; }
			case MX_C_RICH : { return _DEC_WS_17E6C914_Rich_Header; }
			default : { return _DEC_WS_18991A24_Other; }
		}
	}

	/**
	 * Gets the name of a status.
	 **/
	std::wstring CPeValidation::StatusName( uint8_t _ui8Status ) {
		switch ( _ui8Status ) {
			case MX_S_ERROR : { return _DEC_WS_9C1C9375_Error; }
			case MX_S_WARNING : { return _DEC_WS_8FF3A55A_Warning; }
			case MX_S_INFO : { return _DEC_WS_AFE59754_Information; }
			case MX_S_NOT_EVALUATED : { return _DEC_WS_8E46DB3B_Not_evaluated; }
			case MX_S_NOT_APPLICABLE : { return _DEC_WS_303A9740_Not_applicable; }
			default : { return _DEC_WS_64761471_Passed; }
		}
	}

	/**
	 * Gets the name of a profile.
	 **/
	std::wstring CPeValidation::ProfileName( uint8_t _ui8Profile ) {
		switch ( _ui8Profile ) {
			case MX_P_STRUCTURAL : { return _DEC_WS_EDCB004D_Structural_only; }
			case MX_P_STRICT : { return _DEC_WS_E8A29CBA_Strict___forensic; }
			default : { return _DEC_WS_D91505B8_Recommended; }
		}
	}

	/**
	 * Gets the name of a page.
	 **/
	std::wstring CPeValidation::PageName( uint8_t _ui8Page ) {
		switch ( _ui8Page ) {
			case MX_PG_OVERVIEW : { return _DEC_WS_1EB5B3ED_Overview; }
			case MX_PG_STRUCTURE : { return _DEC_WS_A4158BF9_PE_Structure; }
			case MX_PG_SECTIONS : { return _DEC_WS_D2E021CE_Sections; }
			case MX_PG_DATA_DIRECTORIES : { return _DEC_WS_BEA255EA_Data_Directories; }
			case MX_PG_IMPORTS : { return _DEC_WS_B728D480_Imports; }
			case MX_PG_EXPORTS : { return _DEC_WS_23932DDC_Exports; }
			case MX_PG_DEPENDENCIES : { return _DEC_WS_F23EAB75_Dependencies; }
			case MX_PG_RESOURCES : { return _DEC_WS_6D97690D_Resources; }
			case MX_PG_RELOCATIONS : { return _DEC_WS_8D744429_Relocations; }
			case MX_PG_EXCEPTIONS : { return _DEC_WS_213551C2_Exception_Table; }
			case MX_PG_TLS : { return _DEC_WS_3A5A5F39_TLS; }
			case MX_PG_LOAD_CONFIG : { return _DEC_WS_FFEF4E12_Load_Configuration; }
			case MX_PG_DEBUG : { return _DEC_WS_8F1EEB0B_Debug_Information; }
			case MX_PG_SIGNATURES : { return _DEC_WS_095750F7_Digital_Signatures; }
			case MX_PG_ENTROPY : { return _DEC_WS_31A8F9E1_Entropy; }
			case MX_PG_DOTNET : { return _DEC_WS_A9F06394__NET_Inspector; }
			case MX_PG_RICH : { return _DEC_WS_17E6C914_Rich_Header; }
			default : { return std::wstring(); }
		}
	}

	/**
	 * Finds the title of a rule in a report.
	 **/
	std::wstring CPeValidation::RuleTitle( const MX_REPORT &_rReport, uint32_t _ui32Rule ) {
		for ( const auto & aRule : _rReport.vRules ) {
			if ( aRule.ui32Rule == _ui32Rule ) { return aRule.wsTitle; }
		}
		return std::wstring();
	}

	/**
	 * Builds a report.
	 **/
	std::wstring CPeValidation::ReportText( const MX_REPORT &_rReport, const std::vector<size_t> &_vResults, uint32_t _ui32Format ) {
		std::wstring wsRet;
		auto fOffset = [&]( const MX_RESULT &_rRes ) { return _rRes.bOffset ? Hex( _rRes.ui64Offset, 8 ) : std::wstring(); };
		switch ( _ui32Format ) {
			case MX_F_CSV : {
				Line( wsRet, _DEC_WS_D80281FD_Rule_Result_Category_Finding_Structure_File_Offset_Length_Observed_Expected_Explanation_Recommended_Action_Prerequisite );
				for ( size_t sIdx : _vResults ) {
					if ( sIdx >= _rReport.vResults.size() ) { continue; }
					const MX_RESULT & rRes = _rReport.vResults[sIdx];
					const std::vector<std::wstring> vCells = { RuleId( rRes.ui32Rule ), StatusName( rRes.ui8Status ), CategoryName( RuleCategory( rRes.ui32Rule ) ), rRes.wsFinding, rRes.wsField,
						fOffset( rRes ), rRes.ui64Length ? std::to_wstring( rRes.ui64Length ) : std::wstring(), rRes.wsObserved, rRes.wsExpected, rRes.wsExplanation, rRes.wsAction,
						rRes.ui32Prereq ? RuleId( rRes.ui32Prereq ) : std::wstring() };
					std::wstring wsRow;
					for ( size_t I = 0; I < vCells.size(); ++I ) {
						if ( I ) { wsRow.push_back( L',' ); }
						wsRow += CsvField( vCells[I] );
					}
					Line( wsRet, wsRow );
				}
				break;
			}
			case MX_F_JSON : {
				const std::wstring wsNl( 1, L'\n' );
				const std::wstring wsComma( 1, L',' );
				auto fKv = [&]( const std::wstring &_wsKey, const std::wstring &_wsValue ) { return JsonString( _wsKey ) + _DEC_WS_5F1EEC4E___ + _wsValue; };
				auto fBool = [&]( bool _bValue ) { return _bValue ? std::wstring( _DEC_WS_FDFC4C8D_true ) : std::wstring( _DEC_WS_2BCD6830_false ); };
				const std::wstring wsIndent( 2, L' ' );
				wsRet = std::wstring( 1, L'{' ) + wsNl;
				wsRet += wsIndent + fKv( _DEC_WS_8C9F3610_file, JsonString( _rReport.wsFile ) ) + wsComma + wsNl;
				wsRet += wsIndent + fKv( _DEC_WS_35DA1C37_fileSize, std::to_wstring( _rReport.ui64FileSize ) ) + wsComma + wsNl;
				wsRet += wsIndent + fKv( _DEC_WS_8157AA0F_profile, JsonString( ProfileName( _rReport.ui8Profile ) ) ) + wsComma + wsNl;
				wsRet += wsIndent + fKv( _DEC_WS_4267D023_complete, fBool( _rReport.bComplete ) ) + wsComma + wsNl;
				std::wstring wsSum( 1, L'{' );
				for ( uint8_t I = 0; I < MX_S_TOTAL; ++I ) {
					if ( I ) { wsSum += _DEC_WS_43865999___; }
					wsSum += fKv( StatusName( I ), std::to_wstring( _rReport.sCounts[I] ) );
				}
				wsSum.push_back( L'}' );
				wsRet += wsIndent + fKv( _DEC_WS_CE286663_summary, wsSum ) + wsComma + wsNl;
				wsRet += wsIndent + JsonString( _DEC_WS_9FA3E414_results ) + _DEC_WS_BF80158A____ + wsNl;
				size_t sDone = 0;
				for ( size_t sIdx : _vResults ) {
					if ( sIdx >= _rReport.vResults.size() ) { continue; }
					const MX_RESULT & rRes = _rReport.vResults[sIdx];
					if ( sDone++ ) { wsRet += wsComma + wsNl; }
					const std::vector<std::wstring> vPairs = {
						fKv( _DEC_WS_46D8ACCC_rule, JsonString( RuleId( rRes.ui32Rule ) ) ),
						fKv( _DEC_WS_136AC113_result, JsonString( StatusName( rRes.ui8Status ) ) ),
						fKv( _DEC_WS_064C19C1_category, JsonString( CategoryName( RuleCategory( rRes.ui32Rule ) ) ) ),
						fKv( _DEC_WS_A7191336_finding, JsonString( rRes.wsFinding ) ),
						fKv( _DEC_WS_6F0137EA_structure, JsonString( rRes.wsField ) ),
						fKv( _DEC_WS_7E1D934D_fileOffset, rRes.bOffset ? std::to_wstring( rRes.ui64Offset ) : std::wstring( _DEC_WS_25CBFC4F_null ) ),
						fKv( _DEC_WS_017D9EB2_length, std::to_wstring( rRes.ui64Length ) ),
						fKv( _DEC_WS_6FBBF1B6_observed, JsonString( rRes.wsObserved ) ),
						fKv( _DEC_WS_5060B8C4_expected, JsonString( rRes.wsExpected ) ),
						fKv( _DEC_WS_8824B30E_explanation, JsonString( rRes.wsExplanation ) ),
						fKv( _DEC_WS_B5250C24_recommendedAction, JsonString( rRes.wsAction ) ),
						fKv( _DEC_WS_4594A238_prerequisite, rRes.ui32Prereq ? JsonString( RuleId( rRes.ui32Prereq ) ) : std::wstring( _DEC_WS_25CBFC4F_null ) ),
					};
					wsRet += std::wstring( 4, L' ' ) + std::wstring( 1, L'{' ) + std::wstring( 1, L' ' );
					for ( size_t I = 0; I < vPairs.size(); ++I ) {
						if ( I ) { wsRet += _DEC_WS_43865999___; }
						wsRet += vPairs[I];
					}
					wsRet += std::wstring( 1, L' ' ) + std::wstring( 1, L'}' );
				}
				wsRet += wsNl + wsIndent + std::wstring( 1, L']' ) + wsNl + std::wstring( 1, L'}' ) + wsNl;
				break;
			}
			default : {
				Line( wsRet, _DEC_WS_F2F468DB_PE_Works_validation_report );
				Line( wsRet, _DEC_WS_DDCAE22F_File__ + _rReport.wsFile );
				Line( wsRet, _DEC_WS_FBA37944_Size__ + Dec( _rReport.ui64FileSize ) + _DEC_WS_C1D51046__bytes );
				Line( wsRet, _DEC_WS_6C74B983_Profile__ + ProfileName( _rReport.ui8Profile ) + (_rReport.bComplete ? std::wstring() : std::wstring( _DEC_WS_921C49E2___incomplete_ )) );
				std::wstring wsSum;
				for ( uint8_t I = 0; I < MX_S_TOTAL; ++I ) {
					if ( I ) { wsSum += _DEC_WS_43865999___; }
					wsSum += StatusName( I ) + std::wstring( 1, L' ' ) + std::to_wstring( _rReport.sCounts[I] );
				}
				Line( wsRet, _DEC_WS_37EE5CCC_Summary__ + wsSum );
				Line( wsRet, std::wstring() );
				for ( size_t sIdx : _vResults ) {
					if ( sIdx >= _rReport.vResults.size() ) { continue; }
					const MX_RESULT & rRes = _rReport.vResults[sIdx];
					Line( wsRet, std::wstring( 1, L'[' ) + StatusName( rRes.ui8Status ) + _DEC_WS_75A2112E___ + RuleId( rRes.ui32Rule ) + _DEC_WS_EF331695___ + rRes.wsFinding );
					auto fField = [&]( const std::wstring &_wsLabel, const std::wstring &_wsValue ) {
						if ( _wsValue.size() ) { Line( wsRet, _DEC_WS_17D132A8_____ + _wsLabel + _DEC_WS_5F1EEC4E___ + _wsValue ); }
					};
					fField( _DEC_WS_FF3A7B97_Category, CategoryName( RuleCategory( rRes.ui32Rule ) ) );
					fField( _DEC_WS_EDF0B549_Structure, rRes.wsField );
					fField( _DEC_WS_7DA1C37A_File_offset, fOffset( rRes ) );
					fField( _DEC_WS_06D19B84_Length, rRes.ui64Length ? Dec( rRes.ui64Length ) + _DEC_WS_C1D51046__bytes : std::wstring() );
					fField( _DEC_WS_96CD93E0_Observed, rRes.wsObserved );
					fField( _DEC_WS_A916DA92_Expected, rRes.wsExpected );
					fField( _DEC_WS_0EB83CD9_Explanation, rRes.wsExplanation );
					fField( _DEC_WS_14D4B546_Recommended_action, rRes.wsAction );
					fField( _DEC_WS_5DA579C0_Prerequisite, rRes.ui32Prereq ? RuleId( rRes.ui32Prereq ) : std::wstring() );
					Line( wsRet, std::wstring() );
				}
			}
		}
		return wsRet;
	}

	/**
	 * Formats a number in hexadecimal with a 0x prefix.
	 **/
	std::wstring CPeValidation::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsDigits;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wsDigits.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
			_ui64Value >>= 4;
		} while ( _ui64Value );
		while ( wsDigits.size() < _ui32Digits ) { wsDigits.push_back( L'0' ); }
		std::reverse( wsDigits.begin(), wsDigits.end() );
		return _DEC_WS_C041DD02_0x + wsDigits;
	}

	/**
	 * Formats a number in decimal with digit grouping.
	 **/
	std::wstring CPeValidation::Dec( uint64_t _ui64Value ) {
		std::wstring wsDigits = std::to_wstring( _ui64Value );
		for ( size_t I = wsDigits.size(); I > 3; I -= 3 ) { wsDigits.insert( I - 3, 1, L',' ); }
		return wsDigits;
	}

}	// namespace mx
