#include "MXDisasmEnums.h"
#include "../Strings/MXStringDecoder.h"

#include <cwctype>


namespace mx {

	namespace {

		/** Kinds of tokens. */
		enum MX_TOKENS : uint8_t {
			MX_T_END,																				/**< The end of the text. */
			MX_T_NAME,																				/**< A name. */
			MX_T_NUMBER,																			/**< A number. */
			MX_T_PUNCT,																				/**< Punctuation (wcPunct, with wcSecond for << and >> and ::). */
			MX_T_BAD,																				/**< Something that cannot be read. */
		};

		/** A token. */
		struct MX_TOKEN {
			std::wstring													wsText;													/**< The text of a name. */
			uint64_t														ui64Value = 0;											/**< The value of a number. */
			size_t															sLine = 1;												/**< The line. */
			wchar_t															wcPunct = 0;											/**< The punctuation. */
			wchar_t															wcSecond = 0;											/**< The second character of two-character punctuation. */
			uint8_t															ui8Kind = MX_T_END;										/**< MX_TOKENS. */
		};

		/**
		 * Class CLexer
		 * \brief Splits enumeration text into tokens.
		 **/
		class CLexer {
		public :
			CLexer( const std::wstring &_wsText ) :
				m_wsText( _wsText ) {
			}


			// == Functions.
			/**
			 * Reads the next token.
			 *
			 * \param _tToken Receives the token.
			 **/
			void															Next( MX_TOKEN &_tToken ) {
				_tToken = MX_TOKEN();
				SkipSpace();
				_tToken.sLine = m_sLine;
				if ( m_sPos >= m_wsText.size() ) { return; }
				const wchar_t wcC = m_wsText[m_sPos];
				if ( std::iswalpha( wcC ) || wcC == L'_' ) {
					while ( m_sPos < m_wsText.size() && (std::iswalnum( m_wsText[m_sPos] ) || m_wsText[m_sPos] == L'_') ) { _tToken.wsText.push_back( m_wsText[m_sPos++] ); }
					_tToken.ui8Kind = MX_T_NAME;
					return;
				}
				if ( std::iswdigit( wcC ) || (wcC == L'$' && m_sPos + 1 < m_wsText.size() && std::iswxdigit( m_wsText[m_sPos+1] )) ) {
					_tToken.ui8Kind = ReadNumber( _tToken.ui64Value ) ? uint8_t( MX_T_NUMBER ) : uint8_t( MX_T_BAD );
					return;
				}
				if ( wcC == L'\'' ) {
					_tToken.ui8Kind = ReadChar( _tToken.ui64Value ) ? uint8_t( MX_T_NUMBER ) : uint8_t( MX_T_BAD );
					return;
				}
				++m_sPos;
				_tToken.ui8Kind = MX_T_PUNCT;
				_tToken.wcPunct = wcC;
				if ( (wcC == L'<' || wcC == L'>' || wcC == L':') && m_sPos < m_wsText.size() && m_wsText[m_sPos] == wcC ) {
					_tToken.wcSecond = wcC;
					++m_sPos;
				}
			}


		protected :
			// == Members.
			/** The text. */
			const std::wstring &											m_wsText;
			/** The position. */
			size_t															m_sPos = 0;
			/** The line. */
			size_t															m_sLine = 1;


			// == Functions.
			/**
			 * Skips spaces and comments.
			 **/
			void															SkipSpace() {
				while ( m_sPos < m_wsText.size() ) {
					const wchar_t wcC = m_wsText[m_sPos];
					if ( wcC == L'\n' ) {
						++m_sLine;
						++m_sPos;
					}
					else if ( std::iswspace( wcC ) ) { ++m_sPos; }
					else if ( wcC == L'/' && m_sPos + 1 < m_wsText.size() && m_wsText[m_sPos+1] == L'/' ) {
						while ( m_sPos < m_wsText.size() && m_wsText[m_sPos] != L'\n' ) { ++m_sPos; }
					}
					else if ( wcC == L'/' && m_sPos + 1 < m_wsText.size() && m_wsText[m_sPos+1] == L'*' ) {
						m_sPos += 2;
						while ( m_sPos < m_wsText.size() && !(m_wsText[m_sPos] == L'*' && m_sPos + 1 < m_wsText.size() && m_wsText[m_sPos+1] == L'/') ) {
							if ( m_wsText[m_sPos] == L'\n' ) { ++m_sLine; }
							++m_sPos;
						}
						m_sPos = std::min( m_sPos + 2, m_wsText.size() );
					}
					else { break; }
				}
			}

			/**
			 * Reads a number (0x1F, $1F, 1Fh, 0b101, 0o17, 017, 31, with optional u and l suffixes).
			 *
			 * \param _ui64Value Receives the value.
			 * \return Returns false if the number is malformed or too large.
			 **/
			bool															ReadNumber( uint64_t &_ui64Value ) {
				std::wstring wsWord;
				if ( m_wsText[m_sPos] == L'$' ) {
					wsWord.push_back( L'$' );
					++m_sPos;
				}
				while ( m_sPos < m_wsText.size() && (std::iswalnum( m_wsText[m_sPos] ) || m_wsText[m_sPos] == L'\'') ) {
					if ( m_wsText[m_sPos] != L'\'' ) { wsWord.push_back( wchar_t( std::towlower( m_wsText[m_sPos] ) ) ); }
					++m_sPos;
				}
				while ( !wsWord.empty() && (wsWord.back() == L'u' || wsWord.back() == L'l') ) { wsWord.pop_back(); }
				uint32_t ui32Radix = 10;
				size_t sStart = 0, sEnd = wsWord.size();
				if ( !wsWord.empty() && wsWord[0] == L'$' ) {
					ui32Radix = 16;
					sStart = 1;
				}
				else if ( wsWord.size() > 2 && wsWord[0] == L'0' && (wsWord[1] == L'x' || wsWord[1] == L'b' || wsWord[1] == L'o') ) {
					ui32Radix = wsWord[1] == L'x' ? 16 : (wsWord[1] == L'b' ? 2 : 8);
					sStart = 2;
				}
				else if ( wsWord.size() > 1 && wsWord.back() == L'h' ) {
					ui32Radix = 16;
					sEnd = wsWord.size() - 1;
				}
				else if ( wsWord.size() > 1 && wsWord[0] == L'0' ) { ui32Radix = 8; }
				if ( sStart >= sEnd ) { return false; }
				uint64_t ui64Value = 0;
				for ( size_t I = sStart; I < sEnd; ++I ) {
					const wchar_t wcC = wsWord[I];
					uint32_t ui32D;
					if ( wcC >= L'0' && wcC <= L'9' ) { ui32D = uint32_t( wcC - L'0' ); }
					else if ( wcC >= L'a' && wcC <= L'f' ) { ui32D = uint32_t( wcC - L'a' ) + 10; }
					else { return false; }
					if ( ui32D >= ui32Radix ) { return false; }
					if ( ui64Value > (UINT64_MAX - ui32D) / ui32Radix ) { return false; }
					ui64Value = ui64Value * ui32Radix + ui32D;
				}
				_ui64Value = ui64Value;
				return true;
			}

			/**
			 * Reads a character constant ('A', '\n', 'AB').
			 *
			 * \param _ui64Value Receives the value (the first character in the highest byte used).
			 * \return Returns false if the constant is malformed.
			 **/
			bool															ReadChar( uint64_t &_ui64Value ) {
				++m_sPos;
				uint64_t ui64Value = 0;
				uint32_t ui32Count = 0;
				while ( m_sPos < m_wsText.size() && m_wsText[m_sPos] != L'\'' ) {
					wchar_t wcC = m_wsText[m_sPos++];
					if ( wcC == L'\n' ) { return false; }
					if ( wcC == L'\\' && m_sPos < m_wsText.size() ) {
						const wchar_t wcE = m_wsText[m_sPos++];
						switch ( wcE ) {
							case L'n' : { wcC = L'\n'; break; }
							case L'r' : { wcC = L'\r'; break; }
							case L't' : { wcC = L'\t'; break; }
							case L'0' : { wcC = 0; break; }
							default : { wcC = wcE; }
						}
					}
					if ( ++ui32Count > 8 ) { return false; }
					ui64Value = (ui64Value << 8) | (uint64_t( wcC ) & 0xFF);
				}
				if ( m_sPos >= m_wsText.size() || !ui32Count ) { return false; }
				++m_sPos;
				_ui64Value = ui64Value;
				return true;
			}
		};

		/**
		 * Class CParser
		 * \brief Reads enumerations from tokens.
		 **/
		class CParser {
		public :
			CParser( const std::wstring &_wsText ) :
				m_lLexer( _wsText ) {
				m_lLexer.Next( m_tCur );
			}


			// == Functions.
			/**
			 * Reads every enumeration.
			 *
			 * \param _vEnums Receives the enumerations.
			 * \return Returns true if there was no error.
			 **/
			bool															ParseAll( std::vector<CDisasmEnums::MX_ENUM> &_vEnums ) {
				const std::wstring wsEnum = CSecureWString( _DEC_WS_0EBEAE51_enum );
				const std::wstring wsFlags = CSecureWString( _DEC_WS_0B0541BA_flags );
				const std::wstring wsTypedef = CSecureWString( _DEC_WS_AFC9A8C2_typedef );
				const std::wstring wsClass = CSecureWString( _DEC_WS_ED4B199F_class );
				const std::wstring wsStruct = CSecureWString( _DEC_WS_BA92D72E_struct );
				while ( m_tCur.ui8Kind != MX_T_END ) {
					if ( Punct( L';' ) ) {
						Advance();
						continue;
					}
					bool bFlags = false, bTypedef = false;
					if ( Name( wsTypedef ) ) {
						bTypedef = true;
						Advance();
					}
					if ( Name( wsFlags ) ) {
						bFlags = true;
						Advance();
					}
					if ( !Name( wsEnum ) ) { return Fail( _DEC_WS_52CAD01A_Expected_enum_ ); }
					Advance();
					if ( Name( wsClass ) || Name( wsStruct ) ) { Advance(); }
					CDisasmEnums::MX_ENUM eEnum;
					eEnum.bFlags = bFlags;
					if ( m_tCur.ui8Kind == MX_T_NAME ) {
						eEnum.swsName = m_tCur.wsText;
						Advance();
					}
					if ( Punct( L':' ) && !m_tCur.wcSecond ) {
						Advance();
						while ( m_tCur.ui8Kind == MX_T_NAME ) { Advance(); }
					}
					if ( !Punct( L'{' ) ) { return Fail( _DEC_WS_A685C6F3_Expected___ ); }
					Advance();
					m_pvCurrent = &eEnum.vMembers;
					uint64_t ui64Next = 0;
					while ( !Punct( L'}' ) ) {
						if ( m_tCur.ui8Kind != MX_T_NAME ) { return Fail( _DEC_WS_50BE8CED_Expected_the_name_of_a_member_ ); }
						CDisasmEnums::MX_MEMBER mMember;
						mMember.swsName = m_tCur.wsText;
						for ( const auto & mOther : eEnum.vMembers ) {
							if ( mOther.swsName == mMember.swsName ) { return Fail( _DEC_WS_A3FB44CB_A_member_has_this_name_already_ ); }
						}
						Advance();
						if ( Punct( L'=' ) ) {
							Advance();
							if ( !Expression( ui64Next ) ) { return false; }
						}
						mMember.ui64Value = ui64Next++;
						eEnum.vMembers.push_back( mMember );
						if ( Punct( L',' ) ) {
							Advance();
							continue;
						}
						if ( !Punct( L'}' ) ) { return Fail( _DEC_WS_FD15DC18_Expected___or___ ); }
					}
					Advance();
					m_pvCurrent = nullptr;
					if ( bTypedef && m_tCur.ui8Kind == MX_T_NAME ) {
						if ( eEnum.swsName.empty() ) { eEnum.swsName = m_tCur.wsText; }
						Advance();
					}
					if ( eEnum.swsName.empty() ) { return Fail( _DEC_WS_72F460B0_The_enumeration_needs_a_name_ ); }
					if ( CDisasmEnums::Find( _vEnums, eEnum.swsName ) != SIZE_MAX ) { return Fail( _DEC_WS_8473D113_An_enumeration_has_this_name_already_ ); }
					if ( !eEnum.bFlags ) {
						size_t sBits = 0;
						bool bAll = !eEnum.vMembers.empty();
						for ( const auto & mMember : eEnum.vMembers ) {
							if ( !mMember.ui64Value ) { continue; }
							if ( mMember.ui64Value & (mMember.ui64Value - 1) ) {
								bAll = false;
								break;
							}
							++sBits;
						}
						eEnum.bFlags = bAll && sBits >= 3;
					}
					_vEnums.push_back( eEnum );
					m_vDone.clear();
					for ( auto & eDone : _vEnums ) { m_vDone.push_back( &eDone ); }
				}
				return true;
			}

			/**
			 * Gets the error.
			 *
			 * \return Returns the description.
			 **/
			const std::wstring &											Error() const { return m_wsError; }

			/**
			 * Gets the line of the error.
			 *
			 * \return Returns the line.
			 **/
			size_t															ErrorLine() const { return m_sErrorLine; }


		protected :
			// == Members.
			/** The lexer. */
			CLexer															m_lLexer;
			/** The current token. */
			MX_TOKEN														m_tCur;
			/** The members of the enumeration being read. */
			std::vector<CDisasmEnums::MX_MEMBER> *							m_pvCurrent = nullptr;
			/** The enumerations read so far. */
			std::vector<const CDisasmEnums::MX_ENUM *>						m_vDone;
			/** The error. */
			std::wstring													m_wsError;
			/** The line of the error. */
			size_t															m_sErrorLine = 0;
			/** The depth of nested expressions. */
			uint32_t														m_ui32Depth = 0;


			// == Functions.
			/**
			 * Moves to the next token.
			 **/
			void															Advance() { m_lLexer.Next( m_tCur ); }

			/**
			 * Determines whether the current token is punctuation.
			 *
			 * \param _wcC The punctuation.
			 * \return Returns true if it is.
			 **/
			bool															Punct( wchar_t _wcC ) const { return m_tCur.ui8Kind == MX_T_PUNCT && m_tCur.wcPunct == _wcC; }

			/**
			 * Determines whether the current token is a name.
			 *
			 * \param _wsName The name.
			 * \return Returns true if it is.
			 **/
			bool															Name( const std::wstring &_wsName ) const { return m_tCur.ui8Kind == MX_T_NAME && m_tCur.wsText == _wsName; }

			/**
			 * Records an error.
			 *
			 * \param _swsText The description.
			 * \return Returns false.
			 **/
			bool															Fail( const CSecureWString &_swsText ) {
				if ( m_wsError.empty() ) {
					m_wsError = _swsText;
					m_sErrorLine = m_tCur.sLine;
				}
				return false;
			}

			/**
			 * Reads an expression (| is the loosest, then ^, &, shifts, + -, * / %).
			 *
			 * \param _ui64Value Receives the value.
			 * \param _ui32Level The level of precedence.
			 * \return Returns true if the expression was read.
			 **/
			bool															Expression( uint64_t &_ui64Value, uint32_t _ui32Level = 0 ) {
				if ( _ui32Level >= 5 ) { return Unary( _ui64Value ); }
				if ( !Expression( _ui64Value, _ui32Level + 1 ) ) { return false; }
				while ( m_tCur.ui8Kind == MX_T_PUNCT ) {
					const wchar_t wcP = m_tCur.wcPunct, wcS = m_tCur.wcSecond;
					bool bMatch = false;
					switch ( _ui32Level ) {
						case 0 : { bMatch = wcP == L'|'; break; }
						case 1 : { bMatch = wcP == L'^'; break; }
						case 2 : { bMatch = wcP == L'&'; break; }
						case 3 : { bMatch = (wcP == L'<' || wcP == L'>') && wcS == wcP; break; }
						case 4 : { bMatch = wcP == L'+' || wcP == L'-'; break; }
						default : {}
					}
					if ( !bMatch ) { break; }
					Advance();
					uint64_t ui64R = 0;
					if ( !Expression( ui64R, _ui32Level + 1 ) ) { return false; }
					switch ( wcP ) {
						case L'|' : { _ui64Value |= ui64R; break; }
						case L'^' : { _ui64Value ^= ui64R; break; }
						case L'&' : { _ui64Value &= ui64R; break; }
						case L'<' : { _ui64Value = ui64R >= 64 ? 0 : (_ui64Value << ui64R); break; }
						case L'>' : { _ui64Value = ui64R >= 64 ? 0 : (_ui64Value >> ui64R); break; }
						case L'+' : { _ui64Value += ui64R; break; }
						case L'-' : { _ui64Value -= ui64R; break; }
						default : {}
					}
				}
				return true;
			}

			/**
			 * Reads a product (* / %).
			 *
			 * \param _ui64Value Receives the value.
			 * \return Returns true if the product was read.
			 **/
			bool															Unary( uint64_t &_ui64Value ) {
				if ( !Atom( _ui64Value ) ) { return false; }
				while ( Punct( L'*' ) || Punct( L'/' ) || Punct( L'%' ) ) {
					const wchar_t wcP = m_tCur.wcPunct;
					Advance();
					uint64_t ui64R = 0;
					if ( !Atom( ui64R ) ) { return false; }
					if ( wcP == L'*' ) { _ui64Value *= ui64R; }
					else {
						if ( !ui64R ) { return Fail( _DEC_WS_034ED26B_Division_by_zero_ ); }
						_ui64Value = wcP == L'/' ? _ui64Value / ui64R : _ui64Value % ui64R;
					}
				}
				return true;
			}

			/**
			 * Reads a number, a name, a parenthesized expression, or a unary operator and its operand.
			 *
			 * \param _ui64Value Receives the value.
			 * \return Returns true if the value was read.
			 **/
			bool															Atom( uint64_t &_ui64Value ) {
				if ( ++m_ui32Depth > 64 ) { return Fail( _DEC_WS_4A650356_The_expression_is_nested_too_deeply_ ); }
				const bool bRet = AtomInner( _ui64Value );
				--m_ui32Depth;
				return bRet;
			}

			/**
			 * Reads a number, a name, a parenthesized expression, or a unary operator and its operand.
			 *
			 * \param _ui64Value Receives the value.
			 * \return Returns true if the value was read.
			 **/
			bool															AtomInner( uint64_t &_ui64Value ) {
				if ( Punct( L'-' ) || Punct( L'~' ) || Punct( L'+' ) || Punct( L'!' ) ) {
					const wchar_t wcP = m_tCur.wcPunct;
					Advance();
					if ( !Atom( _ui64Value ) ) { return false; }
					if ( wcP == L'-' ) { _ui64Value = 0 - _ui64Value; }
					else if ( wcP == L'~' ) { _ui64Value = ~_ui64Value; }
					else if ( wcP == L'!' ) { _ui64Value = _ui64Value ? 0 : 1; }
					return true;
				}
				if ( Punct( L'(' ) ) {
					Advance();
					if ( !Expression( _ui64Value ) ) { return false; }
					if ( !Punct( L')' ) ) { return Fail( _DEC_WS_2E08F925_Expected___ ); }
					Advance();
					return true;
				}
				if ( m_tCur.ui8Kind == MX_T_NUMBER ) {
					_ui64Value = m_tCur.ui64Value;
					Advance();
					return true;
				}
				if ( m_tCur.ui8Kind == MX_T_NAME ) {
					std::wstring wsFirst = m_tCur.wsText;
					Advance();
					if ( Punct( L':' ) && m_tCur.wcSecond == L':' ) {
						Advance();
						if ( m_tCur.ui8Kind != MX_T_NAME ) { return Fail( _DEC_WS_50BE8CED_Expected_the_name_of_a_member_ ); }
						const std::wstring wsMember = m_tCur.wsText;
						Advance();
						for ( const auto * peEnum : m_vDone ) {
							if ( std::wstring( peEnum->swsName ) != wsFirst ) { continue; }
							for ( const auto & mMember : peEnum->vMembers ) {
								if ( std::wstring( mMember.swsName ) == wsMember ) {
									_ui64Value = mMember.ui64Value;
									return true;
								}
							}
						}
						return Fail( _DEC_WS_BEC82F2F_Unknown_name_ );
					}
					if ( m_pvCurrent ) {
						for ( const auto & mMember : (*m_pvCurrent) ) {
							if ( std::wstring( mMember.swsName ) == wsFirst ) {
								_ui64Value = mMember.ui64Value;
								return true;
							}
						}
					}
					for ( const auto * peEnum : m_vDone ) {
						for ( const auto & mMember : peEnum->vMembers ) {
							if ( std::wstring( mMember.swsName ) == wsFirst ) {
								_ui64Value = mMember.ui64Value;
								return true;
							}
						}
					}
					return Fail( _DEC_WS_BEC82F2F_Unknown_name_ );
				}
				return Fail( _DEC_WS_60182606_Expected_a_value_ );
			}
		};

		/**
		 * Appends a value in hexadecimal (0x1F), or in decimal below 10.
		 *
		 * \param _wsText The text to which to append.
		 * \param _ui64Value The value.
		 **/
		void																AppendValue( std::wstring &_wsText, uint64_t _ui64Value ) {
			if ( _ui64Value < 10 ) {
				_wsText.push_back( wchar_t( L'0' + _ui64Value ) );
				return;
			}
			_wsText.push_back( L'0' );
			_wsText.push_back( L'x' );
			wchar_t wcDigits[16];
			size_t sCount = 0;
			while ( _ui64Value ) {
				const uint32_t ui32D = uint32_t( _ui64Value & 0xF );
				wcDigits[sCount++] = wchar_t( ui32D < 10 ? (L'0' + ui32D) : (L'A' + ui32D - 10) );
				_ui64Value >>= 4;
			}
			while ( sCount ) { _wsText.push_back( wcDigits[--sCount] ); }
		}

	}	// namespace


	// == Functions.
	/**
	 * Parses enumerations.
	 *
	 * \param _wsText The text.
	 * \param _vEnums Receives the enumerations (unchanged if the text has an error).
	 * \param _wsError Receives a description of the first error.
	 * \param _sLine Receives the line (from 1) of the first error.
	 * \return Returns true if the text was parsed.
	 **/
	bool CDisasmEnums::Parse( const std::wstring &_wsText, std::vector<MX_ENUM> &_vEnums, std::wstring &_wsError, size_t &_sLine ) {
		_wsError.clear();
		_sLine = 0;
		try {
			std::vector<MX_ENUM> vEnums;
			vEnums.reserve( 256 );
			CParser pParser( _wsText );
			if ( !pParser.ParseAll( vEnums ) ) {
				_wsError = pParser.Error();
				_sLine = pParser.ErrorLine();
				return false;
			}
			_vEnums = std::move( vEnums );
			return true;
		}
		catch ( ... ) {
			_wsError = CSecureWString( _DEC_WS_F39F91A5_Out_of_memory_ );
			return false;
		}
	}

	/**
	 * Writes enumerations as text that Parse() reads back.
	 *
	 * \param _vEnums The enumerations.
	 * \return Returns the text.
	 **/
	std::wstring CDisasmEnums::Text( const std::vector<MX_ENUM> &_vEnums ) {
		std::wstring wsRet;
		const std::wstring wsEnum = CSecureWString( _DEC_WS_F50E1089_enum_ );
		const std::wstring wsFlags = CSecureWString( _DEC_WS_C2D39096_flags_ );
		for ( const auto & eEnum : _vEnums ) {
			if ( !wsRet.empty() ) {
				wsRet.push_back( L'\r' );
				wsRet.push_back( L'\n' );
			}
			if ( eEnum.bFlags ) { wsRet += wsFlags; }
			wsRet += wsEnum;
			wsRet += eEnum.swsName;
			wsRet.push_back( L' ' );
			wsRet.push_back( L'{' );
			wsRet.push_back( L'\r' );
			wsRet.push_back( L'\n' );
			for ( const auto & mMember : eEnum.vMembers ) {
				wsRet.push_back( L'\t' );
				wsRet += mMember.swsName;
				wsRet.push_back( L' ' );
				wsRet.push_back( L'=' );
				wsRet.push_back( L' ' );
				AppendValue( wsRet, mMember.ui64Value );
				wsRet.push_back( L',' );
				wsRet.push_back( L'\r' );
				wsRet.push_back( L'\n' );
			}
			wsRet.push_back( L'}' );
			wsRet.push_back( L';' );
			wsRet.push_back( L'\r' );
			wsRet.push_back( L'\n' );
		}
		return wsRet;
	}

	/**
	 * Names a value with the members of an enumeration.
	 *
	 * \param _eEnum The enumeration.
	 * \param _ui64Value The value.
	 * \param _ui32Bits The size of the value, in bits.
	 * \param _wsText Receives the name (a member, or members joined by | with any bits left over in hexadecimal).
	 * \return Returns false if no member describes the value.
	 **/
	bool CDisasmEnums::Format( const MX_ENUM &_eEnum, uint64_t _ui64Value, uint32_t _ui32Bits, std::wstring &_wsText ) {
		_wsText.clear();
		const uint64_t ui64Mask = (_ui32Bits == 0 || _ui32Bits >= 64) ? ~0ULL : ((1ULL << _ui32Bits) - 1);
		const uint64_t ui64Value = _ui64Value & ui64Mask;
		for ( const auto & mMember : _eEnum.vMembers ) {
			if ( (mMember.ui64Value & ui64Mask) == ui64Value ) {
				_wsText = mMember.swsName;
				return true;
			}
		}
		if ( !_eEnum.bFlags || !ui64Value ) { return false; }
		uint64_t ui64Left = ui64Value;
		for ( const auto & mMember : _eEnum.vMembers ) {
			const uint64_t ui64M = mMember.ui64Value & ui64Mask;
			if ( !ui64M || (ui64M & ui64Left) != ui64M ) { continue; }
			if ( !_wsText.empty() ) {
				_wsText.push_back( L' ' );
				_wsText.push_back( L'|' );
				_wsText.push_back( L' ' );
			}
			_wsText += mMember.swsName;
			ui64Left &= ~ui64M;
		}
		if ( _wsText.empty() ) { return false; }
		if ( ui64Left ) {
			_wsText.push_back( L' ' );
			_wsText.push_back( L'|' );
			_wsText.push_back( L' ' );
			AppendValue( _wsText, ui64Left );
		}
		return true;
	}

	/**
	 * Finds an enumeration by name.
	 *
	 * \param _vEnums The enumerations.
	 * \param _wsName The name.
	 * \return Returns the index, or SIZE_MAX.
	 **/
	size_t CDisasmEnums::Find( const std::vector<MX_ENUM> &_vEnums, const std::wstring &_wsName ) {
		for ( size_t I = 0; I < _vEnums.size(); ++I ) {
			if ( std::wstring( _vEnums[I].swsName ) == _wsName ) { return I; }
		}
		return SIZE_MAX;
	}

}	// namespace mx
