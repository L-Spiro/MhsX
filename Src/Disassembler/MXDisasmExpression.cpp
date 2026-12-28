#include "MXDisasmExpression.h"

#include <EEExpEval.h>
#include <EEExpEvalLexer.h>
#include <Gen/EEExpEvalParser.h>

#include <cstring>
#include <sstream>


namespace mx {

	CDisasmExpression::CDisasmExpression() {
	}
	CDisasmExpression::~CDisasmExpression() {
		Reset();
	}

	// == Functions.
	/**
	 * Parses an expression.
	 *
	 * \param _sExpression The expression (UTF-8).
	 * \param _pdiIdentifiers The source of the values of names, or nullptr.  It must outlive the parsed expression.
	 * \param _bTreatAsHex If true, numbers without a prefix or suffix are hexadecimal.
	 * \return Returns true if the expression was parsed.
	 **/
	bool CDisasmExpression::Parse( const std::string &_sExpression, const CDisasmIdentifiers * _pdiIdentifiers, bool _bTreatAsHex ) {
		Reset();
		m_pdiIdentifiers = _pdiIdentifiers;
		try {
			std::istringstream isStream( _sExpression );
			std::unique_ptr<ee::CExpEvalLexer> upLexer = std::make_unique<ee::CExpEvalLexer>( &isStream );
			std::unique_ptr<ee::CExpEvalContainer> upContainer = std::make_unique<ee::CExpEvalContainer>( upLexer.get() );
			upContainer->SetIdentifierHandler( IdentifierHandler, reinterpret_cast<uintptr_t>(this) );
			upContainer->SetStringHandler( IdentifierHandler, reinterpret_cast<uintptr_t>(this) );
			upContainer->SetAddressHandler( AddressHandler, reinterpret_cast<uintptr_t>(this) );
			upContainer->SetTreatAsHex( _bTreatAsHex );
			ee::CExpEvalParser epParser( upLexer.get(), upContainer.get() );
			upLexer->SetContainer( (*upContainer) );
			int iRet = 1;
			try {
				iRet = epParser.parse();
			}
			catch ( ... ) { iRet = 1; }
			upContainer->ExpWasParsed();
			if ( iRet != 0 ) {
				m_pdiIdentifiers = nullptr;
				return false;
			}
			upContainer->Parsed();
			m_upContainer = std::move( upContainer );
			return true;
		}
		catch ( ... ) {
			Reset();
			return false;
		}
	}

	/**
	 * Evaluates the parsed expression.
	 *
	 * \param _ui64Result Receives the result (as an unsigned integer).
	 * \return Returns true if the expression was parsed and evaluated.
	 **/
	bool CDisasmExpression::Evaluate( uint64_t &_ui64Result ) const {
		_ui64Result = 0;
		if ( !m_upContainer ) { return false; }
		try {
			ee::CExpEvalContainer::EE_RESULT rRes = {};
			rRes.ncType = ee::EE_NC_INVALID;
			if ( !m_upContainer->Resolve( rRes ) ) { return false; }
			if ( rRes.ncType == ee::EE_NC_INVALID ) { return false; }
			rRes = m_upContainer->ConvertResultOrObject( rRes, ee::EE_NC_UNSIGNED );
			if ( rRes.ncType != ee::EE_NC_UNSIGNED ) { return false; }
			_ui64Result = rRes.u.ui64Val;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Forgets the expression.
	 **/
	void CDisasmExpression::Reset() {
		m_upContainer.reset();
		m_pdiIdentifiers = nullptr;
	}

	/**
	 * Parses and evaluates an expression once.
	 *
	 * \param _sExpression The expression (UTF-8).
	 * \param _pdiIdentifiers The source of the values of names, or nullptr.
	 * \param _bTreatAsHex If true, numbers without a prefix or suffix are hexadecimal.
	 * \param _ui64Result Receives the result.
	 * \return Returns true if the expression was parsed and evaluated.
	 **/
	bool CDisasmExpression::Evaluate( const std::string &_sExpression, const CDisasmIdentifiers * _pdiIdentifiers, bool _bTreatAsHex, uint64_t &_ui64Result ) {
		_ui64Result = 0;
		CDisasmExpression deExp;
		if ( !deExp.Parse( _sExpression, _pdiIdentifiers, _bTreatAsHex ) ) { return false; }
		return deExp.Evaluate( _ui64Result );
	}

	/**
	 * The identifier (and string) handler of the expression evaluator.
	 *
	 * \param _sIdentifier The name.
	 * \param _uiptrData The CDisasmExpression.
	 * \param _peecContainer The container.
	 * \param _rResult Receives the value.
	 * \return Returns true if the name is known.
	 **/
	bool EE_CALLBACK CDisasmExpression::IdentifierHandler( const std::string &_sIdentifier, uintptr_t _uiptrData, ee::CExpEvalContainer * /*_peecContainer*/, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		const CDisasmExpression * pdeThis = reinterpret_cast<const CDisasmExpression *>(_uiptrData);
		if ( !pdeThis || !pdeThis->m_pdiIdentifiers ) { return false; }
		uint64_t ui64Value = 0;
		try {
			if ( !pdeThis->m_pdiIdentifiers->ResolveIdentifier( _sIdentifier, ui64Value ) ) { return false; }
		}
		catch ( ... ) { return false; }
		_rResult.ncType = ee::EE_NC_UNSIGNED;
		_rResult.u.ui64Val = ui64Value;
		return true;
	}

	/**
	 * The address (dereference) handler of the expression evaluator.
	 *
	 * \param _ui64Address The address.
	 * \param _ctType The type to read.
	 * \param _uiptrData The CDisasmExpression.
	 * \param _peecContainer The container.
	 * \param _rResult Receives the value.
	 * \return Returns true if the memory was read.
	 **/
	bool EE_CALLBACK CDisasmExpression::AddressHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData, ee::CExpEvalContainer * /*_peecContainer*/, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
		const CDisasmExpression * pdeThis = reinterpret_cast<const CDisasmExpression *>(_uiptrData);
		if ( !pdeThis || !pdeThis->m_pdiIdentifiers ) { return false; }
		size_t sSize = 0;
		bool bSigned = false;
		switch ( _ctType ) {
			case ee::EE_CT_INT8 : { sSize = 1; bSigned = true; break; }
			case ee::EE_CT_INT16 : { sSize = 2; bSigned = true; break; }
			case ee::EE_CT_INT32 : { sSize = 4; bSigned = true; break; }
			case ee::EE_CT_INT64 : { sSize = 8; bSigned = true; break; }
			case ee::EE_CT_UINT8 : { sSize = 1; break; }
			case ee::EE_CT_UINT16 : { sSize = 2; break; }
			case ee::EE_CT_UINT32 : { sSize = 4; break; }
			case ee::EE_CT_UINT64 : { sSize = 8; break; }
			default : { return false; }
		}
		uint8_t ui8Bytes[8] = {};
		try {
			if ( !pdeThis->m_pdiIdentifiers->ReadMemory( _ui64Address, ui8Bytes, sSize ) ) { return false; }
		}
		catch ( ... ) { return false; }
		uint64_t ui64Value = 0;
		for ( size_t I = sSize; I--; ) { ui64Value = (ui64Value << 8) | ui8Bytes[I]; }
		if ( bSigned ) {
			const uint32_t ui32Shift = uint32_t( 64 - sSize * 8 );
			_rResult.ncType = ee::EE_NC_SIGNED;
			_rResult.u.i64Val = ui32Shift ? (int64_t( ui64Value << ui32Shift ) >> ui32Shift) : int64_t( ui64Value );
		}
		else {
			_rResult.ncType = ee::EE_NC_UNSIGNED;
			_rResult.u.ui64Val = ui64Value;
		}
		return true;
	}

}	// namespace mx
