#include "MXDisasmExport.h"
#include "../Strings/MXStringDecoder.h"

#include <algorithm>
#include <map>
#include <set>


namespace mx {

	namespace {

		/** How the usual assembler of an instruction set writes things. */
		struct MX_ASM_SYNTAX {
			std::wstring											wsComment;			/**< The comment characters, with a space after them. */
			std::wstring											wsOrigin;			/**< The origin directive (empty if the assembler has none that sets an absolute address). */
			bool													bEquates = true;	/**< The assembler has equates. */
			bool													bEqu = false;		/**< Equates are written NAME equ VALUE (otherwise NAME = VALUE). */
		};

		/**
		 * Gets the syntax of the usual assembler of the space being viewed.
		 *
		 * \param _ddDoc The document.
		 * \return Returns the syntax.
		 **/
		MX_ASM_SYNTAX												SyntaxOf( const CDisasmDocument &_ddDoc ) {
			MX_ASM_SYNTAX asRet;
			const uint32_t ui32Arch = _ddDoc.Arch() ? _ddDoc.Arch()->Architecture() : uint32_t( MX_DA_UNKNOWN );
			const uint16_t ui16Family = _ddDoc.Arch() ? _ddDoc.Arch()->Decoder().IsaInfo().ui16Family : uint16_t( MX_DF_UNKNOWN );
			switch ( ui16Family ) {
				case MX_DF_ARM : {
					asRet.wsComment = CSecureWString( _DEC_WS_8ACE7D32___ );
					break;
				}
				case MX_DF_MIPS : {
					asRet.wsComment = ui32Arch == MX_DA_PS2_VU ? CSecureWString( _DEC_WS_4605DD0F___ ) : CSecureWString( _DEC_WS_C41E4556___ );
					break;
				}
				case MX_DF_X86 : {
					asRet.wsComment = CSecureWString( _DEC_WS_4605DD0F___ );
					asRet.wsOrigin = CSecureWString( _DEC_WS_7215BA80_org );
					asRet.bEqu = true;
					break;
				}
				case MX_DF_6502 : {
					asRet.wsComment = CSecureWString( _DEC_WS_4605DD0F___ );
					asRet.wsOrigin = CSecureWString( _DEC_WS_ECFD6483__org );
					break;
				}
				default : {
					asRet.wsComment = CSecureWString( _DEC_WS_4605DD0F___ );
				}
			}
			if ( ui32Arch == MX_DA_PICA200 ) { asRet.bEquates = false; }
			return asRet;
		}

		/**
		 * Gets the C type of an element of defined data.
		 *
		 * \param _ui8Type The CDisasmDocument::MX_DATA_TYPES value.
		 * \param _ui32PointerBytes The size of a pointer.
		 * \return Returns the type.
		 **/
		CSecureWString												CType( uint8_t _ui8Type, uint32_t _ui32PointerBytes ) {
			switch ( _ui8Type ) {
				case CDisasmDocument::MX_DT_BYTE : { return _DEC_WS_8EABC011_uint8_t; }
				case CDisasmDocument::MX_DT_WORD : {}
				case CDisasmDocument::MX_DT_STRING16 : { return _DEC_WS_A32A93D6_uint16_t; }
				case CDisasmDocument::MX_DT_DWORD : { return _DEC_WS_0E2AF381_uint32_t; }
				case CDisasmDocument::MX_DT_QWORD : { return _DEC_WS_3D797F01_uint64_t; }
				case CDisasmDocument::MX_DT_FLOAT : { return _DEC_WS_C9A55E95_float; }
				case CDisasmDocument::MX_DT_DOUBLE : { return _DEC_WS_DAE7F2EF_double; }
				case CDisasmDocument::MX_DT_STRING : { return _DEC_WS_8CFE579F_char; }
				case CDisasmDocument::MX_DT_POINTER : {
					if ( _ui32PointerBytes <= 2 ) { return _DEC_WS_A32A93D6_uint16_t; }
					if ( _ui32PointerBytes <= 4 ) { return _DEC_WS_0E2AF381_uint32_t; }
					return _DEC_WS_3D797F01_uint64_t;
				}
				default : { return _DEC_WS_8EABC011_uint8_t; }
			}
		}

		/**
		 * Gets the name a script gives an element of defined data (byte, word, dword, qword, float, double, string, or string16).
		 *
		 * \param _ui8Type The CDisasmDocument::MX_DATA_TYPES value.
		 * \param _ui32PointerBytes The size of a pointer.
		 * \return Returns the name.
		 **/
		CSecureWString												ScriptType( uint8_t _ui8Type, uint32_t _ui32PointerBytes ) {
			switch ( _ui8Type ) {
				case CDisasmDocument::MX_DT_WORD : { return _DEC_WS_C3F17511_word; }
				case CDisasmDocument::MX_DT_DWORD : { return _DEC_WS_48258C9D_dword; }
				case CDisasmDocument::MX_DT_QWORD : { return _DEC_WS_E025946F_qword; }
				case CDisasmDocument::MX_DT_FLOAT : { return _DEC_WS_C9A55E95_float; }
				case CDisasmDocument::MX_DT_DOUBLE : { return _DEC_WS_DAE7F2EF_double; }
				case CDisasmDocument::MX_DT_STRING : { return _DEC_WS_9EBEB2A9_string; }
				case CDisasmDocument::MX_DT_STRING16 : { return _DEC_WS_1294CB6A_string16; }
				case CDisasmDocument::MX_DT_POINTER : {
					if ( _ui32PointerBytes <= 2 ) { return _DEC_WS_C3F17511_word; }
					if ( _ui32PointerBytes <= 4 ) { return _DEC_WS_48258C9D_dword; }
					return _DEC_WS_E025946F_qword;
				}
				default : { return _DEC_WS_9DC09A6E_byte; }
			}
		}

	}	// namespace

	// == Functions.
	/**
	 * Writes the space being viewed.
	 *
	 * \param _ddDoc The document.
	 * \param _oOptions What to write.
	 * \param _sSink Receives the text.
	 * \return Returns false if nothing could be written, memory ran out, or the sink stopped.
	 **/
	bool CDisasmExport::Write( const CDisasmDocument &_ddDoc, const MX_OPTIONS &_oOptions, const MX_SINK &_sSink ) {
		if ( !_ddDoc.Source() || !_ddDoc.Arch() || !_sSink || _oOptions.ui8Format >= MX_EF_TOTAL ) { return false; }
		try {
			MX_WRITER wWriter;
			wWriter.pddDoc = &_ddDoc;
			wWriter.psSink = &_sSink;
			wWriter.oOptions = _oOptions;
			switch ( _oOptions.ui8Format ) {
				case MX_EF_ASM : {
					WriteListing( wWriter, false );
					break;
				}
				case MX_EF_LST : {
					WriteListing( wWriter, true );
					break;
				}
				case MX_EF_MAP : {
					WriteMap( wWriter );
					break;
				}
				case MX_EF_HEADER : {
					WriteHeader( wWriter );
					break;
				}
				case MX_EF_IDC : {}
				case MX_EF_PYTHON : {
					WriteScript( wWriter, _oOptions.ui8Format == MX_EF_PYTHON );
					break;
				}
				default : { return false; }
			}
			if ( wWriter.bStopped ) { return false; }
			return wWriter.Flush();
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Gets the usual file extension of a format (without the dot).
	 *
	 * \param _ui8Format The MX_FORMATS value.
	 * \return Returns the extension.
	 **/
	CSecureWString CDisasmExport::Extension( uint8_t _ui8Format ) {
		try {
			switch ( _ui8Format ) {
				case MX_EF_ASM : { return _DEC_WS_81454FD5_asm; }
				case MX_EF_LST : { return _DEC_WS_EDF67446_lst; }
				case MX_EF_MAP : { return _DEC_WS_93ADAABB_map; }
				case MX_EF_HEADER : { return _DEC_WS_916B06E7_h; }
				case MX_EF_IDC : { return _DEC_WS_6D6DB7FC_idc; }
				case MX_EF_PYTHON : { return _DEC_WS_473FA291_py; }
				default : {}
			}
		}
		catch ( ... ) {}
		return CSecureWString();
	}

	/**
	 * Converts text to UTF-8.
	 *
	 * \param _wsText The text (UTF-16 or UTF-32, as wchar_t is).
	 * \return Returns the UTF-8 text.
	 **/
	std::string CDisasmExport::ToUtf8( const std::wstring &_wsText ) {
		std::string sRet;
		sRet.reserve( _wsText.size() );
		for ( size_t I = 0; I < _wsText.size(); ++I ) {
			uint32_t ui32Char = uint32_t( _wsText[I] );
			if ( ui32Char >= 0xD800 && ui32Char <= 0xDBFF && I + 1 < _wsText.size() && uint32_t( _wsText[I+1] ) >= 0xDC00 && uint32_t( _wsText[I+1] ) <= 0xDFFF ) {
				ui32Char = 0x10000 + ((ui32Char - 0xD800) << 10) + (uint32_t( _wsText[I+1] ) - 0xDC00);
				++I;
			}
			else if ( (ui32Char >= 0xD800 && ui32Char <= 0xDFFF) || ui32Char > 0x10FFFF ) { ui32Char = 0xFFFD; }
			if ( ui32Char < 0x80 ) { sRet.push_back( char( ui32Char ) ); }
			else if ( ui32Char < 0x800 ) {
				sRet.push_back( char( 0xC0 | (ui32Char >> 6) ) );
				sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
			}
			else if ( ui32Char < 0x10000 ) {
				sRet.push_back( char( 0xE0 | (ui32Char >> 12) ) );
				sRet.push_back( char( 0x80 | ((ui32Char >> 6) & 0x3F) ) );
				sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
			}
			else {
				sRet.push_back( char( 0xF0 | (ui32Char >> 18) ) );
				sRet.push_back( char( 0x80 | ((ui32Char >> 12) & 0x3F) ) );
				sRet.push_back( char( 0x80 | ((ui32Char >> 6) & 0x3F) ) );
				sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
			}
		}
		return sRet;
	}

	/**
	 * Makes a C identifier from a name (other characters become _, and a name that starts with a digit gets a _ in front).
	 *
	 * \param _wsName The name.
	 * \return Returns the identifier.
	 **/
	std::wstring CDisasmExport::Identifier( const std::wstring &_wsName ) {
		std::wstring wsRet;
		for ( wchar_t wcThis : _wsName ) {
			const bool bOk = (wcThis >= L'a' && wcThis <= L'z') || (wcThis >= L'A' && wcThis <= L'Z') || (wcThis >= L'0' && wcThis <= L'9') || wcThis == L'_';
			wsRet.push_back( bOk ? wcThis : L'_' );
		}
		if ( wsRet.empty() || (wsRet[0] >= L'0' && wsRet[0] <= L'9') ) { wsRet.insert( wsRet.begin(), L'_' ); }
		return wsRet;
	}

	/**
	 * Adds a line (and its line ending).
	 *
	 * \param _wsLine The line.
	 **/
	void CDisasmExport::MX_WRITER::Line( const std::wstring &_wsLine ) {
		if ( bStopped ) { return; }
		std::wstring wsTrimmed = _wsLine;
		while ( !wsTrimmed.empty() && (wsTrimmed.back() == L' ' || wsTrimmed.back() == L'\t') ) { wsTrimmed.pop_back(); }
		sBuffer += ToUtf8( wsTrimmed );
		if ( oOptions.bCrLf ) { sBuffer.push_back( '\r' ); }
		sBuffer.push_back( '\n' );
		if ( sBuffer.size() >= 0x10000 ) { Flush(); }
	}

	/**
	 * Gives the sink what is buffered.
	 *
	 * \return Returns false if the sink asked to stop.
	 **/
	bool CDisasmExport::MX_WRITER::Flush() {
		if ( bStopped ) { return false; }
		if ( sBuffer.empty() ) { return true; }
		if ( !(*psSink)( sBuffer ) ) { bStopped = true; }
		sBuffer.clear();
		return !bStopped;
	}

	/**
	 * Determines whether an address is in the range being written.
	 *
	 * \param _ui64Address The address.
	 * \return Returns true if the address is written.
	 **/
	bool CDisasmExport::MX_WRITER::InRange( uint64_t _ui64Address ) const {
		if ( !oOptions.ui64End ) { return true; }
		return _ui64Address >= oOptions.ui64First && _ui64Address < oOptions.ui64End;
	}

	/**
	 * Writes the lines that describe the source, as comments.
	 *
	 * \param _wWriter The writer.
	 * \param _wsComment The comment characters (with the space after them).
	 **/
	void CDisasmExport::WriteAbout( MX_WRITER &_wWriter, const std::wstring &_wsComment ) {
		const CDisasmDocument & ddDoc = (*_wWriter.pddDoc);
		auto fLine = [&]( const CSecureWString &_swsLabel, const std::wstring &_wsValue ) {
			std::wstring wsLine = _wsComment;
			wsLine += _swsLabel;
			wsLine += _wsValue;
			_wWriter.Line( wsLine );
		};
		fLine( _DEC_WS_7EE13281_Exported_by_The_Codefather_, std::wstring() );
		fLine( _DEC_WS_62C0970A_Source__, ddDoc.Source()->Name() );
		if ( !ddDoc.Space().swsName.empty() ) { fLine( _DEC_WS_5969D0FF_Space__, ddDoc.Space().swsName ); }
		fLine( _DEC_WS_827019B6_Instruction_set__, ddDoc.Arch()->Name() );
		uint64_t ui64First = ddDoc.Space().ui64First, ui64Last = ddDoc.Space().Last();
		if ( _wWriter.oOptions.ui64End ) {
			ui64First = std::max( ui64First, _wWriter.oOptions.ui64First );
			ui64Last = std::min( ui64Last, _wWriter.oOptions.ui64End - 1 );
		}
		std::wstring wsRange = ddDoc.AddressText( ui64First, true );
		wsRange.push_back( wchar_t( 0x2013 ) );
		wsRange += ddDoc.AddressText( ui64Last, true );
		fLine( _wWriter.oOptions.ui64End ? _DEC_WS_16FFCEE8_Selected_addresses__ : _DEC_WS_E5753C37_Addresses__, wsRange );
		const uint32_t ui32Banks = ddDoc.Source()->Banks( ddDoc.SpaceIndex() );
		if ( ui32Banks > 1 ) {
			std::wstring wsBank = std::to_wstring( ddDoc.Source()->Bank( ddDoc.SpaceIndex() ) );
			wsBank += CSecureWString( _DEC_WS_CA3410D6__of_ );
			wsBank += std::to_wstring( ui32Banks );
			fLine( _DEC_WS_D6BC0E79_Bank__, wsBank );
		}
	}

	/**
	 * Writes assembly source or a listing.
	 *
	 * \param _wWriter The writer.
	 * \param _bListing True for a listing (addresses and bytes), false for assembly source.
	 **/
	void CDisasmExport::WriteListing( MX_WRITER &_wWriter, bool _bListing ) {
		const CDisasmDocument & ddDoc = (*_wWriter.pddDoc);
		const MX_ASM_SYNTAX asSyntax = SyntaxOf( ddDoc );
		const std::vector<CDisasmDocument::MX_LINE> & vLines = ddDoc.Lines();
		const CDisasmArch::MX_COLUMNS cCols = ddDoc.Arch()->ListingColumns();
		const size_t sAddrWidth = size_t( ddDoc.AddressDigits() ) + 2;
		const size_t sBytesWidth = size_t( std::max<uint32_t>( cCols.ui32Bytes, 8 ) ) + 2;
		const size_t sMnWidth = _bListing ? size_t( std::max<uint32_t>( cCols.ui32Mnemonic, 6 ) ) + 1 : 8;
		const size_t sOpWidth = size_t( std::max<uint32_t>( cCols.ui32Operands, 16 ) ) + 1;
		WriteAbout( _wWriter, asSyntax.wsComment );
		_wWriter.Line( std::wstring() );

		std::vector<CDisasmSource::MX_SEGMENT> vSegments;
		ddDoc.Source()->Segments( ddDoc.SpaceIndex(), vSegments );

		size_t sFirst = 0;
		while ( sFirst < vLines.size() && !_wWriter.InRange( vLines[sFirst].ui64Address ) ) { ++sFirst; }
		std::set<uint64_t> sLabels, sEquated;
		std::map<uint64_t, std::wstring> mMissing;
		auto fEquate = [&]( const std::wstring &_wsName, uint64_t _ui64Address ) {
			std::wstring wsLine = asSyntax.bEquates ? std::wstring() : asSyntax.wsComment;
			wsLine += _wsName;
			wsLine += asSyntax.bEqu ? std::wstring( CSecureWString( _DEC_WS_370E7034__equ_ ) ) : std::wstring( CSecureWString( _DEC_WS_968AF784____ ) );
			wsLine += ddDoc.AddressText( _ui64Address, true );
			_wWriter.Line( wsLine );
		};
		if ( !_bListing ) {
			for ( size_t I = sFirst; I < vLines.size(); ++I ) {
				if ( !_wWriter.InRange( vLines[I].ui64Address ) ) { continue; }
				if ( vLines[I].ui8Kind == CDisasmDocument::MX_LK_LABEL ) { sLabels.insert( vLines[I].ui64Address ); }
			}
			std::vector<CDisasmDocument::MX_NAME> vNames;
			ddDoc.Names( vNames, true );
			bool bAny = false;
			for ( const auto & nName : vNames ) {
				if ( sLabels.count( nName.ui64Address ) ) { continue; }
				if ( !bAny ) {
					std::wstring wsHead = asSyntax.wsComment;
					wsHead += CSecureWString( _DEC_WS_04ED7A85_Names_that_no_line_below_defines_ );
					_wWriter.Line( wsHead );
					bAny = true;
				}
				fEquate( nName.swsName, nName.ui64Address );
				sEquated.insert( nName.ui64Address );
			}
			if ( bAny ) { _wWriter.Line( std::wstring() ); }
		}
		const bool bModes = !_bListing && ddDoc.Analysis().HasModes();
		uint32_t ui32Mode = 0;
		if ( bModes ) {
			WriteTemplate( _wWriter, _DEC_WS_A37503D6___syntax_unified__arm );
			_wWriter.Line( std::wstring() );
		}
		bool bNeedOrigin = !_bListing;
		auto fOrigin = [&]( uint64_t _ui64Address ) {
			std::wstring wsOrg;
			if ( asSyntax.wsOrigin.empty() ) {
				wsOrg = asSyntax.wsComment;
				wsOrg += CSecureWString( _DEC_WS_2AFFD489_Loaded_at_ );
			}
			else {
				wsOrg.push_back( L'\t' );
				wsOrg += asSyntax.wsOrigin;
				wsOrg.push_back( L' ' );
			}
			wsOrg += ddDoc.AddressText( _ui64Address, true );
			_wWriter.Line( wsOrg );
			bNeedOrigin = false;
		};

		size_t sSeg = SIZE_MAX;
		size_t sCount = 0;
		for ( size_t I = sFirst; I < vLines.size() && !_wWriter.bStopped; ++I ) {
			const CDisasmDocument::MX_LINE & lLine = vLines[I];
			if ( !_wWriter.InRange( lLine.ui64Address ) ) {
				if ( _wWriter.oOptions.ui64End && lLine.ui64Address >= _wWriter.oOptions.ui64End ) { break; }
				continue;
			}
			for ( size_t J = 0; J < vSegments.size(); ++J ) {
				const CDisasmSource::MX_SEGMENT & sThis = vSegments[J];
				if ( J == sSeg || lLine.ui64Address < sThis.ui64First || lLine.ui64Address - sThis.ui64First >= std::max<uint64_t>( sThis.ui64Size, 1 ) ) { continue; }
				sSeg = J;
				std::wstring wsSeg = asSyntax.wsComment;
				wsSeg += CSecureWString( _DEC_WS_2DDAB931_Segment_ );
				wsSeg += sThis.swsName;
				wsSeg += CSecureWString( _DEC_WS_E1E89EA7___ );
				wsSeg += ddDoc.AddressText( sThis.ui64First, true );
				wsSeg.push_back( wchar_t( 0x2013 ) );
				wsSeg += ddDoc.AddressText( sThis.ui64First + (sThis.ui64Size ? sThis.ui64Size - 1 : 0), true );
				wsSeg.push_back( L')' );
				_wWriter.Line( std::wstring() );
				_wWriter.Line( wsSeg );
				break;
			}
			if ( bNeedOrigin && lLine.ui8Kind != CDisasmDocument::MX_LK_GAP && lLine.ui8Kind != CDisasmDocument::MX_LK_SEPARATOR ) { fOrigin( lLine.ui64Address ); }
			if ( bModes && lLine.ui8Kind == CDisasmDocument::MX_LK_CODE ) {
				const uint32_t ui32Now = ddDoc.Analysis().ModeAt( lLine.ui64Address ) & MX_DM_THUMB;
				if ( ui32Now != ui32Mode ) {
					ui32Mode = ui32Now;
					WriteTemplate( _wWriter, ui32Now ? _DEC_WS_CF883688___thumb : _DEC_WS_A732D638___arm );
				}
			}
			CDisasmDocument::MX_LINE_TEXT ltText;
			if ( !ddDoc.LineText( I, ltText, false ) ) { continue; }
			if ( !_bListing && ltText.bTarget && !sLabels.count( ltText.ui64Target ) && !sEquated.count( ltText.ui64Target ) && !mMissing.count( ltText.ui64Target ) ) {
				const std::wstring wsName = ddDoc.AddressName( ltText.ui64Target );
				if ( !wsName.empty() && Identifier( wsName ) == wsName ) { mMissing.emplace( ltText.ui64Target, wsName ); }
			}
			const bool bComment = !ltText.wsComment.empty() && (ltText.bUserComment || _wWriter.oOptions.bAutoComments || lLine.ui8Kind == CDisasmDocument::MX_LK_GAP);
			std::wstring wsLine;
			if ( _bListing ) {
				wsLine = ltText.wsAddress;
				Pad( wsLine, sAddrWidth );
			}
			switch ( lLine.ui8Kind ) {
				case CDisasmDocument::MX_LK_SEPARATOR : {
					_wWriter.Line( std::wstring() );
					continue;
				}
				case CDisasmDocument::MX_LK_LABEL : {
					if ( _bListing ) { Pad( wsLine, sAddrWidth + sBytesWidth ); }
					wsLine += ltText.wsMnemonic;
					break;
				}
				case CDisasmDocument::MX_LK_GAP : {
					std::wstring wsGap = asSyntax.wsComment;
					wsGap += ltText.wsComment;
					if ( _bListing ) {
						Pad( wsLine, sAddrWidth + sBytesWidth );
						wsLine += wsGap;
						_wWriter.Line( wsLine );
						continue;
					}
					_wWriter.Line( wsGap );
					if ( !asSyntax.wsOrigin.empty() ) {
						bNeedOrigin = true;
						continue;
					}
					std::wstring wsMn, wsOps;
					std::vector<MX_DIS_TOKEN> vTokens;
					ddDoc.Arch()->FillText( lLine.ui64Size, 0, wsMn, wsOps, vTokens );
					if ( !wsMn.empty() ) {
						wsLine.push_back( L'\t' );
						wsLine += wsMn;
						Pad( wsLine, 1 + sMnWidth );
						wsLine += wsOps;
						_wWriter.Line( wsLine );
					}
					continue;
				}
				default : {
					if ( _bListing ) {
						wsLine += ltText.wsBytes;
						Pad( wsLine, sAddrWidth + sBytesWidth );
					}
					else { wsLine.push_back( L'\t' ); }
					const size_t sStart = wsLine.size();
					wsLine += ltText.wsMnemonic;
					if ( !ltText.wsOperands.empty() ) {
						Pad( wsLine, sStart + sMnWidth );
						wsLine += ltText.wsOperands;
					}
					if ( bComment ) { Pad( wsLine, sStart + sMnWidth + sOpWidth ); }
				}
			}
			if ( bComment ) {
				if ( lLine.ui8Kind == CDisasmDocument::MX_LK_LABEL ) { wsLine.push_back( L' ' ); }
				wsLine += asSyntax.wsComment;
				wsLine += ltText.wsComment;
			}
			_wWriter.Line( wsLine );
			if ( (++sCount & 0xFF) == 0 ) { _wWriter.Flush(); }
		}
		if ( !mMissing.empty() ) {
			_wWriter.Line( std::wstring() );
			std::wstring wsHead = asSyntax.wsComment;
			wsHead += CSecureWString( _DEC_WS_78F01A53_Names_used_above_that_no_exported_line_defines_ );
			_wWriter.Line( wsHead );
			for ( const auto & pMissing : mMissing ) { fEquate( pMissing.second, pMissing.first ); }
		}
	}

	/**
	 * Writes a map.
	 *
	 * \param _wWriter The writer.
	 **/
	void CDisasmExport::WriteMap( MX_WRITER &_wWriter ) {
		const CDisasmDocument & ddDoc = (*_wWriter.pddDoc);
		std::vector<CDisasmSource::MX_SEGMENT> vSegments;
		Segments( ddDoc, vSegments );
		const uint32_t ui32Digits = ddDoc.Space().Last() > 0xFFFFFFFFULL ? 16 : 8;
		_wWriter.Line( std::wstring() );
		_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_F743D33B__Start_________Length_____Name___________________Class ) ) );
		auto fSegNum = [&]( std::wstring &_wsLine, size_t _sSeg ) {
			_wsLine.push_back( L' ' );
			AppendHex( _wsLine, _sSeg, 4 );
			_wsLine.push_back( L':' );
		};
		for ( size_t I = 0; I < vSegments.size(); ++I ) {
			const CDisasmSource::MX_SEGMENT & sSeg = vSegments[I];
			std::wstring wsLine;
			fSegNum( wsLine, I + 1 );
			AppendHex( wsLine, 0, ui32Digits );
			wsLine.push_back( L' ' );
			AppendHex( wsLine, sSeg.ui64Size, 9 );
			wsLine.push_back( L'H' );
			wsLine.push_back( L' ' );
			wsLine += sSeg.swsName;
			Pad( wsLine, 49 );
			if ( sSeg.ui32Flags & (CDisasmSource::MX_GF_CODE | CDisasmSource::MX_GF_EXECUTE) ) { wsLine += CSecureWString( _DEC_WS_4180DD2C_CODE ); }
			else if ( sSeg.ui32Flags & CDisasmSource::MX_GF_UNINITIALIZED ) { wsLine += CSecureWString( _DEC_WS_EFAB8E65_BSS ); }
			else { wsLine += CSecureWString( _DEC_WS_9B661ED7_DATA ); }
			_wWriter.Line( wsLine );
		}
		_wWriter.Line( std::wstring() );
		_wWriter.Line( std::wstring() );
		_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_8CAB0181___Address_________Publics_by_Value ) ) );
		_wWriter.Line( std::wstring() );
		auto fAddress = [&]( std::wstring &_wsLine, uint64_t _ui64Address ) {
			size_t sSeg = SIZE_MAX;
			for ( size_t I = 0; I < vSegments.size(); ++I ) {
				if ( _ui64Address >= vSegments[I].ui64First && _ui64Address - vSegments[I].ui64First < std::max<uint64_t>( vSegments[I].ui64Size, 1 ) ) {
					sSeg = I;
					break;
				}
			}
			fSegNum( _wsLine, sSeg == SIZE_MAX ? 0 : sSeg + 1 );
			AppendHex( _wsLine, sSeg == SIZE_MAX ? _ui64Address : _ui64Address - vSegments[sSeg].ui64First, ui32Digits );
		};
		std::vector<CDisasmDocument::MX_NAME> vNames;
		ddDoc.Names( vNames, true );
		size_t sCount = 0;
		for ( const auto & nName : vNames ) {
			if ( !_wWriter.InRange( nName.ui64Address ) ) { continue; }
			std::wstring wsLine;
			fAddress( wsLine, nName.ui64Address );
			wsLine += std::wstring( 7, L' ' );
			wsLine += nName.swsName;
			_wWriter.Line( wsLine );
			if ( (++sCount & 0xFF) == 0 ) { _wWriter.Flush(); }
		}
		uint64_t ui64Entry = 0;
		if ( ddDoc.EntryPoint( ui64Entry ) ) {
			_wWriter.Line( std::wstring() );
			std::wstring wsLine = CSecureWString( _DEC_WS_2F8C4E7B_Program_entry_point_at );
			fAddress( wsLine, ui64Entry );
			_wWriter.Line( wsLine );
		}
	}

	/**
	 * Writes a C header.
	 *
	 * \param _wWriter The writer.
	 **/
	void CDisasmExport::WriteHeader( MX_WRITER &_wWriter ) {
		const CDisasmDocument & ddDoc = (*_wWriter.pddDoc);
		const std::wstring wsComment = CSecureWString( _DEC_WS_E522C06A____ );
		WriteAbout( _wWriter, wsComment );
		_wWriter.Line( std::wstring() );
		_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_33DE8666__pragma_once ) ) );
		_wWriter.Line( std::wstring() );
		_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_AC4A370B__include__stdint_h_ ) ) );
		const bool b64 = ddDoc.Space().Last() > 0xFFFFFFFFULL;
		const uint32_t ui32Digits = b64 ? 16 : 8;
		auto fNumber = [&]( std::wstring &_wsDst, uint64_t _ui64Value ) {
			_wsDst += CSecureWString( _DEC_WS_C041DD02_0x );
			AppendHex( _wsDst, _ui64Value, ui32Digits );
			_wsDst += b64 ? CSecureWString( _DEC_WS_20377A71_ull ) : CSecureWString( _DEC_WS_F26D6A3E_u );
		};
		std::set<std::wstring> sUsed;
		auto fUnique = [&]( std::wstring _wsId ) {
			std::wstring wsTry = _wsId;
			for ( uint32_t I = 2; sUsed.count( wsTry ); ++I ) {
				wsTry = _wsId;
				wsTry.push_back( L'_' );
				wsTry += std::to_wstring( I );
			}
			sUsed.insert( wsTry );
			return wsTry;
		};

		std::vector<CDisasmDocument::MX_NAME> vNames;
		ddDoc.Names( vNames, true );
		std::map<uint64_t, std::wstring> mIds;
		static const uint8_t ui8Order[] = { CDisasmDocument::MX_NK_ENTRY, CDisasmDocument::MX_NK_FUNCTION, CDisasmDocument::MX_NK_THUNK, CDisasmDocument::MX_NK_LABEL,
			CDisasmDocument::MX_NK_DATA, CDisasmDocument::MX_NK_IMPORT, CDisasmDocument::MX_NK_STRING, CDisasmDocument::MX_NK_HARDWARE };
		const CSecureWString swsKinds[] = { _DEC_WS_1A9AE9AD_Entry_points, _DEC_WS_C15DAFAF_Functions, _DEC_WS_0B6AFE3F_Thunks__functions_that_only_jump_elsewhere_, _DEC_WS_B27D0727_Labels, _DEC_WS_0DC15C5D_Data,
			_DEC_WS_C764FEF2_Import_slots, _DEC_WS_7B275369_Strings, _DEC_WS_B3EAF191_Hardware_registers };
		for ( size_t K = 0; K < std::size( ui8Order ); ++K ) {
			bool bAny = false;
			for ( const auto & nName : vNames ) {
				if ( nName.ui8Kind != ui8Order[K] || !_wWriter.InRange( nName.ui64Address ) ) { continue; }
				if ( !bAny ) {
					_wWriter.Line( std::wstring() );
					std::wstring wsHead = wsComment;
					wsHead += swsKinds[K];
					wsHead.push_back( L'.' );
					_wWriter.Line( wsHead );
					bAny = true;
				}
				const std::wstring wsId = fUnique( Identifier( nName.swsName ) );
				mIds.emplace( nName.ui64Address, wsId );
				std::wstring wsLine = CSecureWString( _DEC_WS_494273BD__define_ADDR_ );
				wsLine += wsId;
				Pad( wsLine, 48 );
				fNumber( wsLine, nName.ui64Address );
				if ( ddDoc.Analysis().HasModes() && (nName.ui8Kind == CDisasmDocument::MX_NK_FUNCTION || nName.ui8Kind == CDisasmDocument::MX_NK_ENTRY ||
					nName.ui8Kind == CDisasmDocument::MX_NK_THUNK) && (ddDoc.Analysis().ModeAt( nName.ui64Address ) & MX_DM_THUMB) ) {
					wsLine.push_back( L'\t' );
					wsLine += CSecureWString( _DEC_WS_99B31866____Thumb__call_address___1__ );
				}
				_wWriter.Line( wsLine );
			}
		}

		std::vector<std::pair<uint64_t, CDisasmDocument::MX_DATA_DEF>> vDefs;
		ddDoc.DataDefs( vDefs );
		bool bAnyDef = false;
		const uint32_t ui32Ptr = ddDoc.Arch()->PointerBytes();
		for ( const auto & pDef : vDefs ) {
			if ( !_wWriter.InRange( pDef.first ) ) { continue; }
			if ( !bAnyDef ) {
				_wWriter.Line( std::wstring() );
				std::wstring wsHead = wsComment;
				wsHead += CSecureWString( _DEC_WS_8239936E_Defined_data__read_and_written_in_place__as_on_the_target__ );
				_wWriter.Line( wsHead );
				bAnyDef = true;
			}
			std::wstring wsName;
			auto aId = mIds.find( pDef.first );
			if ( aId != mIds.end() ) { wsName = aId->second; }
			else {
				wsName = CSecureWString( _DEC_WS_FDC060F9_data_ );
				AppendHex( wsName, pDef.first, ddDoc.AddressDigits() );
				wsName = fUnique( wsName );
			}
			const bool bString = pDef.second.ui8Type == CDisasmDocument::MX_DT_STRING || pDef.second.ui8Type == CDisasmDocument::MX_DT_STRING16;
			const bool bArray = bString || pDef.second.ui32Count > 1;
			std::wstring wsLine = CSecureWString( _DEC_WS_8D72E438__define_VAR_ );
			wsLine += wsName;
			Pad( wsLine, 48 );
			wsLine += CSecureWString( _DEC_WS_70C87ED0____volatile_ );
			wsLine += CType( pDef.second.ui8Type, ui32Ptr );
			if ( bArray ) {
				wsLine += CSecureWString( _DEC_WS_EF408B69______ );
				wsLine += std::to_wstring( pDef.second.ui32Count );
				wsLine += CSecureWString( _DEC_WS_0C7EA98A___ );
			}
			else { wsLine += CSecureWString( _DEC_WS_EAD5CBB6____ ); }
			fNumber( wsLine, pDef.first );
			wsLine.push_back( L')' );
			_wWriter.Line( wsLine );
		}

		const std::vector<CDisasmEnums::MX_ENUM> & vEnums = ddDoc.Enums();
		if ( !vEnums.empty() ) {
			_wWriter.Line( std::wstring() );
			std::wstring wsHead = wsComment;
			wsHead += CSecureWString( _DEC_WS_EDC0C364_Enumerations_ );
			_wWriter.Line( wsHead );
		}
		for ( const auto & eEnum : vEnums ) {
			bool bFits = true;
			for ( const auto & mMember : eEnum.vMembers ) {
				if ( mMember.ui64Value > 0x7FFFFFFFULL ) { bFits = false; }
			}
			if ( !bFits ) {
				std::wstring wsLine = wsComment;
				wsLine += eEnum.swsName;
				wsLine += CSecureWString( _DEC_WS_D3764530___values_too_large_for_a_C_enumeration__ );
				_wWriter.Line( wsLine );
				for ( const auto & mMember : eEnum.vMembers ) {
					wsLine = CSecureWString( _DEC_WS_04EA2FA7__define_ );
					wsLine += Identifier( mMember.swsName );
					Pad( wsLine, 48 );
					wsLine += CSecureWString( _DEC_WS_C041DD02_0x );
					AppendHex( wsLine, mMember.ui64Value, 1 );
					wsLine += CSecureWString( _DEC_WS_20377A71_ull );
					_wWriter.Line( wsLine );
				}
				continue;
			}
			std::wstring wsLine = CSecureWString( _DEC_WS_F50E1089_enum_ );
			wsLine += Identifier( eEnum.swsName );
			wsLine += CSecureWString( _DEC_WS_138A9EE9___ );
			if ( eEnum.bFlags ) {
				wsLine.push_back( L'\t' );
				wsLine += wsComment;
				wsLine += CSecureWString( _DEC_WS_22C7B8A7_Flags_ );
			}
			_wWriter.Line( wsLine );
			for ( const auto & mMember : eEnum.vMembers ) {
				wsLine = std::wstring( 1, L'\t' );
				wsLine += Identifier( mMember.swsName );
				wsLine += CSecureWString( _DEC_WS_BC777178____0x );
				AppendHex( wsLine, mMember.ui64Value, 1 );
				wsLine.push_back( L',' );
				_wWriter.Line( wsLine );
			}
			_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_6A43FC60___ ) ) );
		}
	}

	/**
	 * Writes an IDC or Python script.
	 *
	 * \param _wWriter The writer.
	 * \param _bPython True for Python, false for IDC.
	 **/
	void CDisasmExport::WriteScript( MX_WRITER &_wWriter, bool _bPython ) {
		const CDisasmDocument & ddDoc = (*_wWriter.pddDoc);
		const std::wstring wsComment = _bPython ? std::wstring( CSecureWString( _DEC_WS_C41E4556___ ) ) : std::wstring( CSecureWString( _DEC_WS_E522C06A____ ) );
		if ( _bPython ) { _wWriter.Line( std::wstring( CSecureWString( _DEC_WS_0A441C28_______coding__utf_8____ ) ) ); }
		WriteAbout( _wWriter, wsComment );
		const CDisasmAnalysis & daAnalysis = ddDoc.Analysis();
		const uint32_t ui32Digits = ddDoc.Space().Last() > 0xFFFFFFFFULL ? 16 : 8;
		const uint32_t ui32Ptr = ddDoc.Arch()->PointerBytes();
		auto fAddr = [&]( std::wstring &_wsDst, uint64_t _ui64Address ) {
			_wsDst += CSecureWString( _DEC_WS_C041DD02_0x );
			AppendHex( _wsDst, _ui64Address, ui32Digits );
		};

		/** Data for the script to make. */
		struct MX_DATA_ITEM {
			uint64_t												ui64Address;		/**< The address. */
			std::wstring											wsType;				/**< The type, as the script names it. */
			uint64_t												ui64Count;			/**< The number of elements. */
		};
		std::vector<MX_DATA_ITEM> vData;
		std::vector<std::pair<uint64_t, CDisasmDocument::MX_DATA_DEF>> vDefs;
		ddDoc.DataDefs( vDefs );
		std::set<uint64_t> sDefined;
		for ( const auto & pDef : vDefs ) {
			if ( !_wWriter.InRange( pDef.first ) ) { continue; }
			vData.push_back( { pDef.first, ScriptType( pDef.second.ui8Type, ui32Ptr ), pDef.second.ui32Count } );
			sDefined.insert( pDef.first );
		}
		for ( const auto & lLine : ddDoc.Lines() ) {
			if ( lLine.ui8Kind != CDisasmDocument::MX_LK_STRING || !_wWriter.InRange( lLine.ui64Address ) || sDefined.count( lLine.ui64Address ) || !lLine.ui64Size ) { continue; }
			const bool b16 = lLine.ui8Type == CDisasmAnalysis::MX_SE_UTF16;
			vData.push_back( { lLine.ui64Address, b16 ? std::wstring( CSecureWString( _DEC_WS_1294CB6A_string16 ) ) : std::wstring( CSecureWString( _DEC_WS_9EBEB2A9_string ) ),
				b16 ? lLine.ui64Size / 2 : lLine.ui64Size } );
		}
		std::sort( vData.begin(), vData.end(), []( const MX_DATA_ITEM &_diA, const MX_DATA_ITEM &_diB ) { return _diA.ui64Address < _diB.ui64Address; } );
		std::vector<CDisasmDocument::MX_NAME> vNames;
		ddDoc.Names( vNames, false );
		std::vector<std::pair<uint64_t, CSecureWString>> vComments;
		ddDoc.UserComments( vComments );

		if ( _bPython ) {
			WriteTemplate( _wWriter, _DEC_WS_D53EDE60___Run_it_in_IDA__File_____Script_file_____or_in_Ghidra__the_Script_Manager__with_Jython_or_PyGhidra_____Set_DELTA_to_how_far_the_file_was_moved_if_it_was_loaded_somewhere_else___DELTA___0_ );
			WriteTemplate( _wWriter, _DEC_WS_3A81521D_FUNCTIONS________address__Thumb_ );
			for ( const auto & fFunc : daAnalysis.Functions() ) {
				if ( !_wWriter.InRange( fFunc.ui64Start ) ) { continue; }
				std::wstring wsLine = std::wstring( { L'\t', L'(' } );
				fAddr( wsLine, fFunc.ui64Start );
				wsLine += (daAnalysis.HasModes() && (daAnalysis.ModeAt( fFunc.ui64Start ) & MX_DM_THUMB)) ? CSecureWString( _DEC_WS_3116E689___1__ ) : CSecureWString( _DEC_WS_30D48CBE___0__ );
				_wWriter.Line( wsLine );
			}
			_wWriter.Line( std::wstring( 1, L']' ) );
			_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_F5284116_NAMES____ ) ) );
			for ( const auto & nName : vNames ) {
				if ( !_wWriter.InRange( nName.ui64Address ) ) { continue; }
				std::wstring wsLine = std::wstring( { L'\t', L'(' } );
				fAddr( wsLine, nName.ui64Address );
				wsLine += CSecureWString( _DEC_WS_43865999___ );
				AppendQuoted( wsLine, nName.swsName, true );
				wsLine += CSecureWString( _DEC_WS_3747E1F7___ );
				_wWriter.Line( wsLine );
			}
			_wWriter.Line( std::wstring( 1, L']' ) );
			_wWriter.Line( std::wstring( CSecureWString( _DEC_WS_45586E72_COMMENTS____ ) ) );
			for ( const auto & pComment : vComments ) {
				if ( !_wWriter.InRange( pComment.first ) ) { continue; }
				std::wstring wsLine = std::wstring( { L'\t', L'(' } );
				fAddr( wsLine, pComment.first );
				wsLine += CSecureWString( _DEC_WS_43865999___ );
				AppendQuoted( wsLine, pComment.second, true );
				wsLine += CSecureWString( _DEC_WS_3747E1F7___ );
				_wWriter.Line( wsLine );
			}
			_wWriter.Line( std::wstring( 1, L']' ) );
			WriteTemplate( _wWriter, _DEC_WS_4FA0E1AD_DATA________address__type__count_ );
			for ( const auto & diItem : vData ) {
				std::wstring wsLine = std::wstring( { L'\t', L'(' } );
				fAddr( wsLine, diItem.ui64Address );
				wsLine += CSecureWString( _DEC_WS_FE98F75F____ );
				wsLine += diItem.wsType;
				wsLine += CSecureWString( _DEC_WS_C01CC211____ );
				wsLine += std::to_wstring( diItem.ui64Count );
				wsLine += CSecureWString( _DEC_WS_3747E1F7___ );
				_wWriter.Line( wsLine );
			}
			_wWriter.Line( std::wstring( 1, L']' ) );
			_wWriter.Line( std::wstring() );
			WriteTemplate( _wWriter, _DEC_WS_98B9A5E1_SIZES______byte___1___word___2___dword___4___qword___8___float___4___double___8___string___1___string16___2____def_run_ida____import_ida_bytes__ida_funcs__ida_idp__ida_nalt__ida_name__ida_segregs__idc_makers______byte___ida_bytes_create_byte___word___ida_bytes_create_word___dword___ida_bytes_create_dword___qword___ida_bytes_create_qword____float___ida_bytes_create_float___double___ida_bytes_create_double___for_ea__thumb_in_FUNCTIONS___ea____DELTA__if_thumb____ida_segregs_split_sreg_range__ea__ida_idp_str2reg___T_____1__ida_segregs_SR_user____ida_funcs_add_func__ea___for_ea__name_in_NAMES___ida_name_set_name__ea___DELTA__name__ida_name_SN_NOWARN___ida_name_SN_NOCHECK___for_ea__text_in_COMMENTS___idc_set_cmt__ea___DELTA__text__0__ );
			WriteTemplate( _wWriter, _DEC_WS_A30BB7AC__for_ea__kind__count_in_DATA___ea____DELTA__size___SIZES_kind____count__ida_bytes_del_items__ea__ida_bytes_DELIT_SIMPLE__size____if_kind_____string_____ida_bytes_create_strlit__ea__size__ida_nalt_STRTYPE_C____elif_kind_____string16_____ida_bytes_create_strlit__ea__size__ida_nalt_STRTYPE_C_16____else____makers_kind___ea__SIZES_kind______if_count___1_____idc_make_array__ea__count____ );
			WriteTemplate( _wWriter, _DEC_WS_F4AF7D5C_def_run_ghidra____from_ghidra_program_model_data_import_ArrayDataType__ByteDataType__WordDataType__DWordDataType__QWordDataType__FloatDataType__DoubleDataType_from_ghidra_program_model_symbol_import_SourceType_from_java_math_import_BigInteger_types______byte___ByteDataType_dataType___word___WordDataType_dataType___dword___DWordDataType_dataType___qword___QWordDataType_dataType____float___FloatDataType_dataType___double___DoubleDataType_dataType___context___currentProgram_getProgramContext___thumb_reg___context_getRegister___TMode____for_ea__thumb_in_FUNCTIONS___a___toAddr__ea___DELTA____try____if_thumb_and_thumb_reg_is_not_None_____context_setValue__thumb_reg__a__a__BigInteger_ONE_____disassemble__a_____if_getFunctionAt__a___is_None_____createFunction__a__None____except_Exception_as_e____print___Function_at__s___s______a__e____ );
			WriteTemplate( _wWriter, _DEC_WS_E49F8A6D__for_ea__name_in_NAMES___a___toAddr__ea___DELTA____try____f___getFunctionAt__a_____if_f_is_not_None_____f_setName__name__SourceType_USER_DEFINED_____else_____createLabel__a__name__True____except_Exception_as_e____print___Name_at__s___s______a__e_____for_ea__text_in_COMMENTS___setEOLComment__toAddr__ea___DELTA____text___for_ea__kind__count_in_DATA___a___toAddr__ea___DELTA____try____clearListing__a__a_add__SIZES_kind____count___1_______if_kind_____string______createAsciiString__a_____elif_kind_____string16______createUnicodeString__a_____else_____dt___types_kind_____createData__a__dt_if_count____1_else_ArrayDataType__dt__count__dt_getLength________except_Exception_as_e____print___Data_at__s___s______a__e______ );
			WriteTemplate( _wWriter, _DEC_WS_7442CCF8_try__import_ida_funcs_in_ida___True_except_ImportError__in_ida___False_if_in_ida__run_ida___else__run_ghidra__ );
			return;
		}

		WriteTemplate( _wWriter, _DEC_WS_C5167CDD____Run_it_in_IDA__File_____Script_file_______Set_d_to_how_far_the_file_was_moved_if_it_was_loaded_somewhere_else____include__idc_idc___static_main_____auto_d__d___0_ );
		auto fCall = [&]( const CSecureWString &_swsFunc, uint64_t _ui64Address, const std::wstring &_wsRest ) {
			std::wstring wsLine = std::wstring( 1, L'\t' );
			wsLine += _swsFunc;
			wsLine += CSecureWString( _DEC_WS_27EA9C9D___ );
			fAddr( wsLine, _ui64Address );
			wsLine += CSecureWString( _DEC_WS_6A3558C0____d );
			wsLine += _wsRest;
			wsLine += CSecureWString( _DEC_WS_3241E93D____ );
			_wWriter.Line( wsLine );
		};
		size_t sCount = 0;
		for ( const auto & fFunc : daAnalysis.Functions() ) {
			if ( !_wWriter.InRange( fFunc.ui64Start ) ) { continue; }
			if ( daAnalysis.HasModes() && (daAnalysis.ModeAt( fFunc.ui64Start ) & MX_DM_THUMB) ) { fCall( _DEC_WS_4241D5C3_split_sreg_range, fFunc.ui64Start, CSecureWString( _DEC_WS_6C670D8C____T___1__SR_user ) ); }
			fCall( _DEC_WS_4C0E7643_add_func, fFunc.ui64Start, std::wstring() );
			if ( (++sCount & 0xFF) == 0 ) { _wWriter.Flush(); }
		}
		for ( const auto & nName : vNames ) {
			if ( !_wWriter.InRange( nName.ui64Address ) ) { continue; }
			std::wstring wsRest = CSecureWString( _DEC_WS_43865999___ );
			AppendQuoted( wsRest, nName.swsName, false );
			wsRest += CSecureWString( _DEC_WS_D88B79BB___SN_NOWARN___SN_NOCHECK );
			fCall( _DEC_WS_CBE49C8F_set_name, nName.ui64Address, wsRest );
		}
		for ( const auto & pComment : vComments ) {
			if ( !_wWriter.InRange( pComment.first ) ) { continue; }
			std::wstring wsRest = CSecureWString( _DEC_WS_43865999___ );
			AppendQuoted( wsRest, pComment.second, false );
			wsRest += CSecureWString( _DEC_WS_7D4B7298___0 );
			fCall( _DEC_WS_4A43076C_set_cmt, pComment.first, wsRest );
		}
		for ( const auto & diItem : vData ) {
			const CSecureWString swsString = _DEC_WS_9EBEB2A9_string, swsString16 = _DEC_WS_1294CB6A_string16, swsByte = _DEC_WS_9DC09A6E_byte, swsWord = _DEC_WS_C3F17511_word, swsDword = _DEC_WS_48258C9D_dword,
				swsQword = _DEC_WS_E025946F_qword, swsFloat = _DEC_WS_C9A55E95_float;
			uint64_t ui64Elem = 1;
			if ( diItem.wsType == std::wstring( swsString16 ) || diItem.wsType == std::wstring( swsWord ) ) { ui64Elem = 2; }
			else if ( diItem.wsType == std::wstring( swsDword ) || diItem.wsType == std::wstring( swsFloat ) ) { ui64Elem = 4; }
			else if ( diItem.wsType == std::wstring( swsQword ) || (diItem.wsType != std::wstring( swsString ) && diItem.wsType != std::wstring( swsByte )) ) { ui64Elem = 8; }
			const uint64_t ui64Size = ui64Elem * diItem.ui64Count;
			std::wstring wsRest = CSecureWString( _DEC_WS_8D8F039C___DELIT_SIMPLE__ );
			wsRest += std::to_wstring( ui64Size );
			fCall( _DEC_WS_E97FE83A_del_items, diItem.ui64Address, wsRest );
			if ( diItem.wsType == std::wstring( swsString ) || diItem.wsType == std::wstring( swsString16 ) ) {
				const bool b16 = diItem.wsType == std::wstring( swsString16 );
				if ( b16 ) { WriteTemplate( _wWriter, _DEC_WS_BB752E43__set_inf_attr__INF_STRTYPE__STRTYPE_C_16___ ); }
				std::wstring wsEnd = CSecureWString( _DEC_WS_43865999___ );
				fAddr( wsEnd, diItem.ui64Address + ui64Size );
				wsEnd += CSecureWString( _DEC_WS_6A3558C0____d );
				fCall( _DEC_WS_690B19ED_create_strlit, diItem.ui64Address, wsEnd );
				if ( b16 ) { WriteTemplate( _wWriter, _DEC_WS_CECEEC7F__set_inf_attr__INF_STRTYPE__STRTYPE_C___ ); }
				continue;
			}
			std::wstring wsFunc = CSecureWString( _DEC_WS_03365E9C_create_ );
			wsFunc += diItem.wsType;
			fCall( CSecureWString( wsFunc ), diItem.ui64Address, std::wstring() );
			if ( diItem.ui64Count > 1 ) {
				std::wstring wsCount = CSecureWString( _DEC_WS_43865999___ );
				wsCount += std::to_wstring( diItem.ui64Count );
				fCall( _DEC_WS_42720E76_make_array, diItem.ui64Address, wsCount );
			}
		}
		_wWriter.Line( std::wstring( 1, L'}' ) );
	}

	/**
	 * Gets the segments of the space being viewed (one for the whole space if the source has none).
	 *
	 * \param _ddDoc The document.
	 * \param _vSegments Receives the segments, sorted by address.
	 **/
	void CDisasmExport::Segments( const CDisasmDocument &_ddDoc, std::vector<CDisasmSource::MX_SEGMENT> &_vSegments ) {
		_vSegments.clear();
		_ddDoc.Source()->Segments( _ddDoc.SpaceIndex(), _vSegments );
		_vSegments.erase( std::remove_if( _vSegments.begin(), _vSegments.end(), []( const CDisasmSource::MX_SEGMENT &_sSeg ) { return _sSeg.ui64Size == 0; } ), _vSegments.end() );
		std::stable_sort( _vSegments.begin(), _vSegments.end(), []( const CDisasmSource::MX_SEGMENT &_sA, const CDisasmSource::MX_SEGMENT &_sB ) { return _sA.ui64First < _sB.ui64First; } );
		if ( _vSegments.empty() ) {
			CDisasmSource::MX_SEGMENT sSeg;
			sSeg.swsName = _ddDoc.Space().swsName.empty() ? CSecureWString( _DEC_WS_DE26038A_SPACE ) : _ddDoc.Space().swsName;
			sSeg.ui64First = _ddDoc.Space().ui64First;
			sSeg.ui64Size = _ddDoc.Space().ui64Size;
			sSeg.ui32Flags = _ddDoc.IsCodeSpace() ? CDisasmSource::MX_GF_CODE : CDisasmSource::MX_GF_DATA;
			_vSegments.push_back( sSeg );
		}
		for ( auto & sSeg : _vSegments ) {
			for ( auto & wcThis : sSeg.swsName ) {
				if ( wcThis == L' ' ) { wcThis = L'_'; }
			}
		}
	}

	/**
	 * Appends a number in hexadecimal with a fixed number of digits.
	 *
	 * \param _wsDst The text.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The number of digits.
	 **/
	void CDisasmExport::AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) {
		wchar_t wcBuf[16];
		uint32_t ui32Len = 0;
		do {
			const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
			wcBuf[ui32Len++] = wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + (ui32D - 10) );
			_ui64Value >>= 4;
		} while ( _ui64Value && ui32Len < 16 );
		for ( uint32_t I = ui32Len; I < _ui32Digits; ++I ) { _wsDst.push_back( L'0' ); }
		while ( ui32Len ) { _wsDst.push_back( wcBuf[--ui32Len] ); }
	}

	/**
	 * Appends a quoted string literal (C, IDC, or Python escapes).
	 *
	 * \param _wsDst The text.
	 * \param _wsText The string.
	 * \param _bPython True for a Python u'' literal (backslash-u escapes), false for a C or IDC "" literal (UTF-8 backslash-x escapes).
	 **/
	void CDisasmExport::AppendQuoted( std::wstring &_wsDst, const std::wstring &_wsText, bool _bPython ) {
		const wchar_t wcQuote = _bPython ? L'\'' : L'"';
		if ( _bPython ) { _wsDst.push_back( L'u' ); }
		_wsDst.push_back( wcQuote );
		auto fEscape = [&]( wchar_t _wcKind, uint32_t _ui32Value, uint32_t _ui32Digits ) {
			_wsDst.push_back( L'\\' );
			_wsDst.push_back( _wcKind );
			AppendHex( _wsDst, _ui32Value, _ui32Digits );
		};
		if ( _bPython ) {
			for ( size_t I = 0; I < _wsText.size(); ++I ) {
				uint32_t ui32Char = uint32_t( _wsText[I] );
				if ( ui32Char >= 0xD800 && ui32Char <= 0xDBFF && I + 1 < _wsText.size() && uint32_t( _wsText[I+1] ) >= 0xDC00 && uint32_t( _wsText[I+1] ) <= 0xDFFF ) {
					ui32Char = 0x10000 + ((ui32Char - 0xD800) << 10) + (uint32_t( _wsText[I+1] ) - 0xDC00);
					++I;
				}
				if ( ui32Char == uint32_t( wcQuote ) || ui32Char == L'\\' ) {
					_wsDst.push_back( L'\\' );
					_wsDst.push_back( wchar_t( ui32Char ) );
				}
				else if ( ui32Char >= 0x20 && ui32Char < 0x7F ) { _wsDst.push_back( wchar_t( ui32Char ) ); }
				else if ( ui32Char > 0xFFFF ) { fEscape( L'U', ui32Char, 8 ); }
				else { fEscape( L'u', ui32Char, 4 ); }
			}
		}
		else {
			const std::string sUtf8 = ToUtf8( _wsText );
			for ( char cThis : sUtf8 ) {
				const uint8_t ui8Char = uint8_t( cThis );
				if ( ui8Char == uint8_t( wcQuote ) || ui8Char == '\\' ) {
					_wsDst.push_back( L'\\' );
					_wsDst.push_back( wchar_t( ui8Char ) );
				}
				else if ( ui8Char >= 0x20 && ui8Char < 0x7F ) { _wsDst.push_back( wchar_t( ui8Char ) ); }
				else { fEscape( L'x', ui8Char, 2 ); }
			}
		}
		_wsDst.push_back( wcQuote );
	}

	/**
	 * Splits a template into lines and writes them: ` ends a line, and a run of ~ starts a new line indented by one tab for each ~.
	 *
	 * \param _wWriter The writer.
	 * \param _swsTemplate The template.
	 **/
	void CDisasmExport::WriteTemplate( MX_WRITER &_wWriter, const CSecureWString &_swsTemplate ) {
		std::wstring wsLine;
		for ( size_t I = 0; I <= _swsTemplate.size(); ++I ) {
			const wchar_t wcThis = I < _swsTemplate.size() ? _swsTemplate[I] : L'`';
			if ( wcThis == L'`' ) {
				_wWriter.Line( wsLine );
				wsLine.clear();
			}
			else if ( wcThis == L'~' ) {
				const bool bStart = I == 0 || _swsTemplate[I-1] != L'~';
				if ( bStart && !wsLine.empty() ) {
					_wWriter.Line( wsLine );
					wsLine.clear();
				}
				wsLine.push_back( L'\t' );
			}
			else { wsLine.push_back( wcThis ); }
		}
	}

	/**
	 * Pads a string with spaces to a width (at least one space is added if the string is not empty and is that wide already).
	 *
	 * \param _wsText The text.
	 * \param _sWidth The width.
	 **/
	void CDisasmExport::Pad( std::wstring &_wsText, size_t _sWidth ) {
		if ( _wsText.size() < _sWidth ) { _wsText.append( _sWidth - _wsText.size(), L' ' ); }
		else if ( !_wsText.empty() && _wsText.back() != L' ' && _wsText.back() != L'\t' ) { _wsText.push_back( L' ' ); }
	}

}	// namespace mx
