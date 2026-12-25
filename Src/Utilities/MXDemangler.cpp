#include "MXDemangler.h"

#include "../MXMhsX.h"
#include "../Strings/MXStringDecoder.h"
#include "MXUtilities.h"

#include <LSWWin.h>

#include <cstdint>
#include <vector>

namespace mx {

	namespace {

		/**
		 * A type being built, split around the place where a declarator (such as "(*)") is inserted.
		 **/
		struct MX_TYPE {
			std::string												sLeft;										/**< The text to the left of the declarator. */
			std::string												sRight;										/**< The text to the right of the declarator (function parameters or array bounds). */
			bool													bParen = false;								/**< True if the declarator is already parenthesized. */
			bool													bFunc = false;								/**< True if the type is a function type. */
			bool													bPack = false;								/**< True if the type is a template-argument pack. */
			uint32_t												ui32Ref = 0;								/**< 1 if the outermost declarator is &, 2 if it is &&, otherwise 0. */
			std::vector<MX_TYPE>									vElems;										/**< The elements of a template-argument pack. */
			size_t													sParam = SIZE_MAX;							/**< The index of the template parameter this type directly refers to, or SIZE_MAX. */
		};

		/**
		 * Decodes one Itanium-ABI symbol.
		 **/
		class CItaniumParser {
		public :
			CItaniumParser( const char * _pcStart, const char * _pcEnd ) :
				m_pcCur( _pcStart ),
				m_pcEnd( _pcEnd ) {}


			// == Functions.
			/**
			 * Decodes the symbol (the text after "_Z").
			 *
			 * \param _sOut Receives the readable name.
			 * \return Returns true if the whole symbol was decoded.
			 **/
			bool													Parse( std::string &_sOut ) {
				std::string sText;
				if ( !ParseSpecialOrEncoding( sText, true ) ) { return false; }
				while ( m_pcCur < m_pcEnd && Peek() == '.' ) {
					const char * pcStart = m_pcCur++;
					if ( !(IsAlpha( Peek() ) || Peek() == '_') ) { return false; }
					while ( m_pcCur < m_pcEnd && (IsAlpha( Peek() ) || Peek() == '_') ) { ++m_pcCur; }
					while ( m_pcCur + 1 < m_pcEnd && Peek() == '.' && IsDigit( Peek( 1 ) ) ) {
						++m_pcCur;
						while ( m_pcCur < m_pcEnd && IsDigit( Peek() ) ) { ++m_pcCur; }
					}
					sText += _DEC_S_6DCC599F___clone_;
					sText.append( pcStart, m_pcCur );
					sText.push_back( ']' );
				}
				if ( m_pcCur != m_pcEnd || sText.size() > MX_MAX_OUTPUT ) { return false; }
				_sOut = sText;
				return true;
			}


		protected :
			// == Enumerations.
			/** Limits. */
			enum MX_LIMITS : size_t {
				MX_MAX_DEPTH										= 192,										/**< The deepest recursion allowed. */
				MX_MAX_SUBS											= 4096,										/**< The most substitution candidates kept. */
				MX_MAX_OUTPUT										= 16384,									/**< The longest result allowed. */
			};


			// == Types.
			/**
			 * Tracks the recursion depth.
			 **/
			struct MX_DEPTH {
				MX_DEPTH( uint32_t &_ui32Depth ) :
					m_ui32Depth( _ui32Depth ) { ++m_ui32Depth; }
				~MX_DEPTH() { --m_ui32Depth; }
				/**
				 * Determines whether the depth is acceptable.
				 *
				 * \return Returns true if the recursion is not too deep.
				 **/
				bool												Ok() const { return m_ui32Depth <= MX_MAX_DEPTH; }
				/** The depth counter. */
				uint32_t &											m_ui32Depth;
			};


			// == Members.
			/** The current position. */
			const char *											m_pcCur;
			/** The end of the symbol. */
			const char *											m_pcEnd;
			/** The substitution candidates. */
			std::vector<MX_TYPE>									m_vSubs;
			/** The template arguments that template parameters refer to. */
			std::vector<MX_TYPE>									m_vTemplateArgs;
			/** The current recursion depth. */
			uint32_t												m_ui32Depth = 0;
			/** The pack element that pack template parameters resolve to during a pack expansion, or SIZE_MAX. */
			size_t													m_sPackIndex = SIZE_MAX;
			/** The size of the last pack a template parameter resolved to during a pack expansion, or SIZE_MAX if none. */
			size_t													m_sPackSize = SIZE_MAX;


			// == Functions.
			/**
			 * Gets a character ahead of the current position.
			 *
			 * \param _sOffset How far ahead to look.
			 * \return Returns the character or '\0' past the end.
			 **/
			char													Peek( size_t _sOffset = 0 ) const {
				return (m_pcCur + _sOffset < m_pcEnd) ? m_pcCur[_sOffset] : '\0';
			}

			/**
			 * Consumes a character if it is next.
			 *
			 * \param _cChar The character.
			 * \return Returns true if the character was consumed.
			 **/
			bool													Consume( char _cChar ) {
				if ( Peek() != _cChar ) { return false; }
				++m_pcCur;
				return true;
			}

			/**
			 * Consumes two characters if they are next.
			 *
			 * \param _cA The first character.
			 * \param _cB The second character.
			 * \return Returns true if the characters were consumed.
			 **/
			bool													Consume2( char _cA, char _cB ) {
				if ( Peek() != _cA || Peek( 1 ) != _cB ) { return false; }
				m_pcCur += 2;
				return true;
			}

			/**
			 * Determines whether a character is a decimal digit.
			 *
			 * \param _cChar The character.
			 * \return Returns true for 0-9.
			 **/
			static bool												IsDigit( char _cChar ) { return _cChar >= '0' && _cChar <= '9'; }

			/**
			 * Determines whether a character is a letter.
			 *
			 * \param _cChar The character.
			 * \return Returns true for A-Z and a-z.
			 **/
			static bool												IsAlpha( char _cChar ) { return (_cChar >= 'a' && _cChar <= 'z') || (_cChar >= 'A' && _cChar <= 'Z'); }

			/**
			 * Converts a type to text.
			 *
			 * \param _tType The type.
			 * \return Returns the text.
			 **/
			static std::string										Str( const MX_TYPE &_tType ) {
				if ( _tType.bFunc && !_tType.bParen ) { return _tType.sLeft + ' ' + _tType.sRight; }
				return _tType.sLeft + _tType.sRight;
			}

			/**
			 * Makes a type from plain text.
			 *
			 * \param _sText The text.
			 * \return Returns the type.
			 **/
			static MX_TYPE											Plain( const std::string &_sText ) {
				MX_TYPE tType;
				tType.sLeft = _sText;
				return tType;
			}

			/**
			 * Adds a substitution candidate.
			 *
			 * \param _tType The candidate.
			 * \return Returns false if there are too many candidates.
			 **/
			bool													AddSub( const MX_TYPE &_tType ) {
				if ( m_vSubs.size() >= MX_MAX_SUBS ) { return false; }
				m_vSubs.push_back( _tType );
				return true;
			}

			/**
			 * Parses a non-negative decimal number.
			 *
			 * \param _ui64Ret Receives the number.
			 * \return Returns true if a number was parsed.
			 **/
			bool													ParseNumber( uint64_t &_ui64Ret ) {
				if ( !IsDigit( Peek() ) ) { return false; }
				_ui64Ret = 0;
				while ( IsDigit( Peek() ) ) {
					if ( _ui64Ret > 100000000ULL ) { return false; }
					_ui64Ret = _ui64Ret * 10 + uint64_t( Peek() - '0' );
					++m_pcCur;
				}
				return true;
			}

			/**
			 * Parses an optional base-36 sequence ID followed by '_' (as in S_, S0_, T_, T0_).
			 *
			 * \param _sRet Receives the index (0 for "_", the value + 1 otherwise).
			 * \return Returns true if the ID was parsed.
			 **/
			bool													ParseSeqId( size_t &_sRet ) {
				if ( Consume( '_' ) ) {
					_sRet = 0;
					return true;
				}
				size_t sVal = 0;
				bool bAny = false;
				while ( IsDigit( Peek() ) || (Peek() >= 'A' && Peek() <= 'Z') ) {
					const char cChar = Peek();
					sVal = sVal * 36 + size_t( IsDigit( cChar ) ? cChar - '0' : cChar - 'A' + 10 );
					if ( sVal > MX_MAX_SUBS * 4 ) { return false; }
					++m_pcCur;
					bAny = true;
				}
				if ( !bAny || !Consume( '_' ) ) { return false; }
				_sRet = sVal + 1;
				return true;
			}

			/**
			 * Parses an optional call offset (h <number> _ or v <number> _ <number> _).
			 *
			 * \return Returns true if the offset was parsed.
			 **/
			bool													ParseCallOffset() {
				uint64_t ui64Tmp;
				if ( Consume( 'h' ) ) {
					Consume( 'n' );
					return ParseNumber( ui64Tmp ) && Consume( '_' );
				}
				if ( Consume( 'v' ) ) {
					Consume( 'n' );
					if ( !ParseNumber( ui64Tmp ) || !Consume( '_' ) ) { return false; }
					Consume( 'n' );
					return ParseNumber( ui64Tmp ) && Consume( '_' );
				}
				return false;
			}

			/**
			 * Parses a special name (vtables, type information, thunks, guard variables) or an encoding.
			 *
			 * \param _sOut Receives the text.
			 * \param _bTop True for the outermost encoding.
			 * \param _bReturnType If false, the return type of a function template is not shown (as in local names).
			 * \return Returns true if the text was parsed.
			 **/
			bool													ParseSpecialOrEncoding( std::string &_sOut, bool _bTop, bool _bReturnType = true ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() ) { return false; }
				if ( Peek() == 'T' && Peek( 1 ) != '_' && !IsDigit( Peek( 1 ) ) ) {
					const char cKind = Peek( 1 );
					m_pcCur += 2;
					std::string sPrefix;
					switch ( cKind ) {
						case 'V' : { sPrefix = _DEC_S_F52BB69D_vtable_for_; break; }
						case 'T' : { sPrefix = _DEC_S_0C8E9217_VTT_for_; break; }
						case 'I' : { sPrefix = _DEC_S_9B33076E_typeinfo_for_; break; }
						case 'S' : { sPrefix = _DEC_S_135EF938_typeinfo_name_for_; break; }
						case 'h' : {}						MX_FALLTHROUGH
						case 'v' : {
							--m_pcCur;
							if ( !ParseCallOffset() ) { return false; }
							std::string sInner;
							if ( !ParseSpecialOrEncoding( sInner, false ) ) { return false; }
							_sOut = (cKind == 'h' ? _DEC_S_6EB559FE_non_virtual_thunk_to_ : _DEC_S_543F721C_virtual_thunk_to_) + sInner;
							return true;
						}
						case 'c' : {
							if ( !ParseCallOffset() || !ParseCallOffset() ) { return false; }
							std::string sInner;
							if ( !ParseSpecialOrEncoding( sInner, false ) ) { return false; }
							_sOut = _DEC_S_2F4FF79C_covariant_return_thunk_to_ + sInner;
							return true;
						}
						case 'H' : {}						MX_FALLTHROUGH
						case 'W' : {
							std::string sName;
							bool bTemplate = false, bSpecial = false;
							std::string sQuals;
							if ( !ParseName( sName, bTemplate, bSpecial, sQuals, false ) ) { return false; }
							_sOut = (cKind == 'H' ? _DEC_S_3DB9BAE3_TLS_init_function_for_ : _DEC_S_5E69FC08_TLS_wrapper_function_for_) + sName;
							return true;
						}
						default : { return false; }
					}
					MX_TYPE tType;
					if ( !ParseType( tType ) ) { return false; }
					_sOut = sPrefix + Str( tType );
					return true;
				}
				if ( Peek() == 'G' && Peek( 1 ) == 'T' && (Peek( 2 ) == 't' || Peek( 2 ) == 'n') ) {
					const bool bSafe = Peek( 2 ) == 'n';
					m_pcCur += 3;
					std::string sInner;
					if ( !ParseEncoding( sInner, false, true ) ) { return false; }
					_sOut = (bSafe ? _DEC_S_3D76E3A2_non_transaction_clone_for_ : _DEC_S_D15A1F0D_transaction_clone_for_) + sInner;
					return true;
				}
				if ( Peek() == 'G' && Peek( 1 ) == 'V' ) {
					m_pcCur += 2;
					std::string sName;
					bool bTemplate = false, bSpecial = false;
					std::string sQuals;
					if ( !ParseName( sName, bTemplate, bSpecial, sQuals, false ) ) { return false; }
					_sOut = _DEC_S_2A48824D_guard_variable_for_ + sName;
					return true;
				}
				return ParseEncoding( _sOut, _bTop, _bReturnType );
			}

			/**
			 * Parses an encoding (a name, followed by the parameter types if it is a function).
			 *
			 * \param _sOut Receives the text.
			 * \param _bTop True for the outermost encoding.
			 * \param _bReturnType If false, the return type of a function template is not shown.
			 * \return Returns true if the encoding was parsed.
			 **/
			bool													ParseEncoding( std::string &_sOut, bool _bTop, bool _bReturnType ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() ) { return false; }
				std::string sName, sQuals;
				bool bTemplate = false, bSpecial = false;
				if ( !ParseName( sName, bTemplate, bSpecial, sQuals, true ) ) { return false; }
				const char cNext = Peek();
				if ( cNext == '\0' || cNext == 'E' || cNext == '.' ) {
					_sOut = sName;
					return true;
				}
				(void)_bTop;
				std::string sReturn;
				if ( bTemplate && !bSpecial ) {
					MX_TYPE tRet;
					if ( !ParseType( tRet ) ) { return false; }
					sReturn = Str( tRet );
				}
				std::string sParams;
				if ( !ParseBareFunctionParams( sParams ) ) { return false; }
				_sOut.clear();
				if ( sReturn.size() && _bReturnType ) {
					_sOut = sReturn;
					_sOut.push_back( ' ' );
				}
				_sOut += sName;
				_sOut += sParams;
				_sOut += sQuals;
				return true;
			}

			/**
			 * Parses parameter types until the end of the encoding or function type.
			 *
			 * \param _sOut Receives "(types)".
			 * \return Returns true if the parameters were parsed.
			 **/
			bool													ParseBareFunctionParams( std::string &_sOut ) {
				std::vector<std::string> vParams;
				bool bAny = false;
				while ( m_pcCur < m_pcEnd && Peek() != 'E' && Peek() != '.' && !(Peek() == 'R' && Peek( 1 ) == 'E') && !(Peek() == 'O' && Peek( 1 ) == 'E') ) {
					MX_TYPE tType;
					if ( !ParseType( tType ) ) { return false; }
					bAny = true;
					if ( tType.bPack && Str( tType ).empty() ) { continue; }
					vParams.push_back( Str( tType ) );
					if ( vParams.size() > 512 ) { return false; }
				}
				if ( !bAny ) { return false; }
				_sOut = _DEC_S_E7B74777__;
				if ( vParams.size() && !(vParams.size() == 1 && vParams[0] == _DEC_S_D27BD9EE_void) ) {
					for ( size_t I = 0; I < vParams.size(); ++I ) {
						if ( I ) { _sOut += _DEC_S_43865999___; }
						_sOut += vParams[I];
					}
				}
				_sOut.push_back( ')' );
				return true;
			}

			/**
			 * Parses a name.
			 *
			 * \param _sOut Receives the name.
			 * \param _bTemplate Receives true if the name ends with template arguments.
			 * \param _bSpecial Receives true if the name is a constructor, destructor, or conversion operator.
			 * \param _sQuals Receives the qualifiers of a member function (" const" and so on).
			 * \param _bEncoding True if the name belongs to an encoding (its template arguments become the current template parameters).
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseName( std::string &_sOut, bool &_bTemplate, bool &_bSpecial, std::string &_sQuals, bool _bEncoding ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() ) { return false; }
				_bTemplate = false;
				_bSpecial = false;
				const char cNext = Peek();
				if ( cNext == 'N' ) { return ParseNestedName( _sOut, _bTemplate, _bSpecial, _sQuals, _bEncoding ); }
				if ( cNext == 'Z' ) { return ParseLocalName( _sOut, _bTemplate, _bSpecial, _sQuals, _bEncoding ); }
				MX_TYPE tName;
				if ( cNext == 'S' && Peek( 1 ) != 't' ) {
					std::string sLast;
					if ( !ParseSubstitution( tName, sLast, false ) ) { return false; }
					if ( Peek() != 'I' ) { return false; }
				}
				else {
					std::string sName;
					if ( Consume2( 'S', 't' ) ) { sName = _DEC_S_30763EFE_std__; }
					std::string sPart, sLast;
					if ( !ParseUnqualifiedName( sPart, sLast, _bSpecial ) ) { return false; }
					sName += sPart;
					tName = Plain( sName );
					if ( Peek() == 'I' && !AddSub( tName ) ) { return false; }
				}
				if ( Peek() == 'I' ) {
					std::vector<MX_TYPE> vArgs;
					std::string sArgs;
					if ( !ParseTemplateArgs( sArgs, vArgs ) ) { return false; }
					if ( _bEncoding ) { m_vTemplateArgs = vArgs; }
					if ( tName.sLeft.size() && tName.sLeft.back() == '<' ) { tName.sLeft.push_back( ' ' ); }
					tName.sLeft += sArgs;
					_bTemplate = true;
				}
				_sOut = Str( tName );
				return true;
			}

			/**
			 * Parses a local name (Z <encoding> E <entity> [<discriminator>]).
			 *
			 * \param _sOut Receives the name.
			 * \param _bTemplate Receives true if the name ends with template arguments.
			 * \param _bSpecial Receives true if the name is a constructor, destructor, or conversion operator.
			 * \param _sQuals Receives the qualifiers of the entity if it is a member function.
			 * \param _bEncoding True if the name belongs to an encoding (otherwise the current template parameters are restored afterward).
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseLocalName( std::string &_sOut, bool &_bTemplate, bool &_bSpecial, std::string &_sQuals, bool _bEncoding ) {
				if ( !Consume( 'Z' ) ) { return false; }
				const std::vector<MX_TYPE> vSaved = m_vTemplateArgs;
				std::string sFunc;
				if ( !ParseSpecialOrEncoding( sFunc, false, false ) || !Consume( 'E' ) ) { return false; }
				if ( Consume( 's' ) ) {
					_sOut = sFunc + _DEC_S_4F991769___string_literal;
				}
				else {
					std::string sEntity;
					if ( !ParseName( sEntity, _bTemplate, _bSpecial, _sQuals, true ) ) { return false; }
					_sOut = sFunc + _DEC_S_A27C1534___ + sEntity;
				}
				if ( Consume( '_' ) ) {
					uint64_t ui64Tmp;
					if ( Consume( '_' ) ) {
						if ( !ParseNumber( ui64Tmp ) || !Consume( '_' ) ) { return false; }
					}
					else if ( !ParseNumber( ui64Tmp ) ) { return false; }
				}
				if ( !_bEncoding ) { m_vTemplateArgs = vSaved; }
				return true;
			}

			/**
			 * Parses a nested name (N [qualifiers] <prefix> <unqualified-name> E).
			 *
			 * \param _sOut Receives the name.
			 * \param _bTemplate Receives true if the name ends with template arguments.
			 * \param _bSpecial Receives true if the name is a constructor, destructor, or conversion operator.
			 * \param _sQuals Receives the qualifiers of a member function.
			 * \param _bEncoding True if the name belongs to an encoding.
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseNestedName( std::string &_sOut, bool &_bTemplate, bool &_bSpecial, std::string &_sQuals, bool _bEncoding ) {
				if ( !Consume( 'N' ) ) { return false; }
				std::string sQuals;
				if ( Consume( 'r' ) ) { sQuals += _DEC_S_4D6F4F3B__restrict; }
				if ( Consume( 'V' ) ) { sQuals = _DEC_S_FF96D5D2__volatile + sQuals; }
				if ( Consume( 'K' ) ) { sQuals = _DEC_S_1A8A3767__const + sQuals; }
				if ( Consume( 'R' ) ) { sQuals += _DEC_S_0650B3A0___; }
				else if ( Consume( 'O' ) ) { sQuals += _DEC_S_D6DF992B____; }
				_sQuals = sQuals;

				std::string sRet, sLast;
				bool bHave = false;
				while ( true ) {
					if ( m_pcCur >= m_pcEnd ) { return false; }
					const char cPeek = Peek();
					if ( cPeek == 'E' ) {
						++m_pcCur;
						break;
					}
					_bTemplate = false;
					if ( cPeek != 'I' ) { _bSpecial = false; }
					if ( cPeek == 'I' ) {
						if ( !bHave ) { return false; }
						std::vector<MX_TYPE> vArgs;
						std::string sArgs;
						if ( !ParseTemplateArgs( sArgs, vArgs ) ) { return false; }
						if ( _bEncoding ) { m_vTemplateArgs = vArgs; }
						if ( sRet.size() && sRet.back() == '<' ) { sRet.push_back( ' ' ); }
						sRet += sArgs;
						_bTemplate = true;
					}
					else if ( cPeek == 'T' ) {
						MX_TYPE tParam;
						if ( !ParseTemplateParam( tParam ) ) { return false; }
						sRet += (bHave ? _DEC_S_A27C1534___ : std::string()) + Str( tParam );
						sLast.clear();
					}
					else if ( cPeek == 'S' && Peek( 1 ) != 't' ) {
						MX_TYPE tSub;
						const bool bFull = true;
						if ( !ParseSubstitution( tSub, sLast, bFull ) ) { return false; }
						if ( bHave ) { return false; }
						sRet = Str( tSub );
						bHave = true;
						continue;
					}
					else if ( cPeek == 'D' && (Peek( 1 ) == 'T' || Peek( 1 ) == 't') ) { return false; }
					else if ( cPeek == 'M' ) {
						++m_pcCur;
						continue;
					}
					else {
						std::string sPart;
						if ( Consume2( 'S', 't' ) ) {
							if ( bHave ) { return false; }
							sRet = _DEC_S_A87A16A8_std;
							bHave = true;
						}
						if ( !ParseUnqualifiedName( sPart, sLast, _bSpecial ) ) { return false; }
						if ( bHave ) { sRet += _DEC_S_A27C1534___; }
						sRet += sPart;
					}
					bHave = true;
					if ( Peek() != 'E' && !AddSub( Plain( sRet ) ) ) { return false; }
				}
				if ( !bHave ) { return false; }
				_sOut = sRet;
				return true;
			}

			/**
			 * Parses an unqualified name (operator, constructor or destructor, source name, or unnamed type).
			 *
			 * \param _sOut Receives the name.
			 * \param _sLast The previous source name (used for constructors and destructors); receives this name if it is a source name.
			 * \param _bSpecial Receives true if the name is a constructor, destructor, or conversion operator.
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseUnqualifiedName( std::string &_sOut, std::string &_sLast, bool &_bSpecial ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() ) { return false; }
				const char cPeek = Peek();
				if ( IsDigit( cPeek ) ) {
					if ( !ParseSourceName( _sOut ) ) { return false; }
					_sLast = _sOut;
				}
				else if ( cPeek == 'C' && (IsDigit( Peek( 1 ) ) || Peek( 1 ) == 'I') ) {
					++m_pcCur;
					const bool bInherited = Consume( 'I' );
					if ( !IsDigit( Peek() ) ) { return false; }
					++m_pcCur;
					if ( bInherited ) {
						MX_TYPE tBase;
						if ( !ParseType( tBase ) ) { return false; }
					}
					if ( _sLast.empty() ) { return false; }
					_sOut = _sLast;
					_bSpecial = true;
				}
				else if ( cPeek == 'D' && IsDigit( Peek( 1 ) ) ) {
					m_pcCur += 2;
					if ( _sLast.empty() ) { return false; }
					_sOut = _DEC_S_65BFB3B6__ + _sLast;
					_bSpecial = true;
				}
				else if ( cPeek == 'U' && Peek( 1 ) == 'l' ) {
					m_pcCur += 2;
					std::string sParams;
					if ( !ParseBareFunctionParams( sParams ) || !Consume( 'E' ) ) { return false; }
					uint64_t ui64Num = 0;
					if ( !Consume( '_' ) ) {
						if ( !ParseNumber( ui64Num ) || !Consume( '_' ) ) { return false; }
						++ui64Num;
					}
					_sOut = _DEC_S_115C058E__lambda + sParams + _DEC_S_70659EFF__ + std::to_string( ui64Num + 1 ) + '}';
				}
				else if ( cPeek == 'U' && Peek( 1 ) == 't' ) {
					m_pcCur += 2;
					uint64_t ui64Num = 0;
					if ( !Consume( '_' ) ) {
						if ( !ParseNumber( ui64Num ) || !Consume( '_' ) ) { return false; }
						++ui64Num;
					}
					_sOut = _DEC_S_97D8D9AB__unnamed_type_ + std::to_string( ui64Num + 1 ) + '}';
				}
				else if ( cPeek == 'L' && IsDigit( Peek( 1 ) ) ) {
					++m_pcCur;
					if ( !ParseSourceName( _sOut ) ) { return false; }
					_sLast = _sOut;
				}
				else if ( (cPeek >= 'a' && cPeek <= 'z') ) {
					bool bConv = false;
					if ( !ParseOperatorName( _sOut, bConv ) ) { return false; }
					_bSpecial = bConv;
					_sLast.clear();
				}
				else { return false; }
				while ( Peek() == 'B' ) {
					++m_pcCur;
					std::string sTag;
					if ( !ParseSourceName( sTag ) ) { return false; }
					_sOut += _DEC_S_331B8FB3__abi_ + sTag + _DEC_S_C7D8C2C4__;
				}
				return true;
			}

			/**
			 * Parses a source name (<length> <identifier>).
			 *
			 * \param _sOut Receives the identifier.
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseSourceName( std::string &_sOut ) {
				uint64_t ui64Len;
				if ( !ParseNumber( ui64Len ) || !ui64Len || ui64Len > uint64_t( m_pcEnd - m_pcCur ) ) { return false; }
				std::string sId( m_pcCur, size_t( ui64Len ) );
				m_pcCur += ui64Len;
				if ( sId.size() >= 10 && sId.compare( 0, 10, _DEC_S_E07170D5__GLOBAL__N ) == 0 ) { sId = _DEC_S_802FC5FA__anonymous_namespace_; }
				_sOut = sId;
				return true;
			}

			/**
			 * Parses an operator name.
			 *
			 * \param _sOut Receives the name.
			 * \param _bConversion Receives true for a conversion operator.
			 * \return Returns true if the name was parsed.
			 **/
			bool													ParseOperatorName( std::string &_sOut, bool &_bConversion ) {
				const char cA = Peek(), cB = Peek( 1 );
				_bConversion = false;
				if ( cA == 'c' && cB == 'v' ) {
					m_pcCur += 2;
					MX_TYPE tType;
					if ( !ParseType( tType ) ) { return false; }
					_sOut = _DEC_S_7304DA54_operator_ + Str( tType );
					_bConversion = true;
					return true;
				}
				if ( cA == 'v' && IsDigit( cB ) ) {
					m_pcCur += 2;
					std::string sName;
					if ( !ParseSourceName( sName ) ) { return false; }
					_sOut = _DEC_S_7304DA54_operator_ + sName;
					return true;
				}
				std::string sOp;
				switch ( (uint32_t( uint8_t( cA ) ) << 8) | uint8_t( cB ) ) {
					case ('n' << 8) | 'w' : { sOp = _DEC_S_15D4ED75__new; break; }
					case ('n' << 8) | 'a' : { sOp = _DEC_S_81BFBD8B__new__; break; }
					case ('d' << 8) | 'l' : { sOp = _DEC_S_D9013BC6__delete; break; }
					case ('d' << 8) | 'a' : { sOp = _DEC_S_21E7FBC4__delete__; break; }
					case ('p' << 8) | 's' : { sOp = _DEC_S_7EBE16CD__; break; }
					case ('n' << 8) | 'g' : { sOp = _DEC_S_97DDB3F8__; break; }
					case ('a' << 8) | 'd' : { sOp = _DEC_S_000F6A70__; break; }
					case ('d' << 8) | 'e' : { sOp = _DEC_S_09B9265B__; break; }
					case ('c' << 8) | 'o' : { sOp = _DEC_S_65BFB3B6__; break; }
					case ('p' << 8) | 'l' : { sOp = _DEC_S_7EBE16CD__; break; }
					case ('m' << 8) | 'i' : { sOp = _DEC_S_97DDB3F8__; break; }
					case ('m' << 8) | 'l' : { sOp = _DEC_S_09B9265B__; break; }
					case ('d' << 8) | 'v' : { sOp = _DEC_S_79D3D2D4__; break; }
					case ('r' << 8) | 'm' : { sOp = _DEC_S_99063BCA__; break; }
					case ('a' << 8) | 'n' : { sOp = _DEC_S_000F6A70__; break; }
					case ('o' << 8) | 'r' : { sOp = _DEC_S_8BB1D29A__; break; }
					case ('e' << 8) | 'o' : { sOp = _DEC_S_5ED1937E__; break; }
					case ('a' << 8) | 'S' : { sOp = _DEC_S_8A6AA39C__; break; }
					case ('p' << 8) | 'L' : { sOp = _DEC_S_6FC1A387___; break; }
					case ('m' << 8) | 'I' : { sOp = _DEC_S_399B0401___; break; }
					case ('m' << 8) | 'L' : { sOp = _DEC_S_76DA92C6___; break; }
					case ('d' << 8) | 'V' : { sOp = _DEC_S_0BAD6683___; break; }
					case ('r' << 8) | 'M' : { sOp = _DEC_S_F1428E09___; break; }
					case ('a' << 8) | 'N' : { sOp = _DEC_S_DA6FDDCA___; break; }
					case ('o' << 8) | 'R' : { sOp = _DEC_S_9A3B6814___; break; }
					case ('e' << 8) | 'O' : { sOp = _DEC_S_3D892E34___; break; }
					case ('l' << 8) | 's' : { sOp = _DEC_S_1D451787___; break; }
					case ('r' << 8) | 's' : { sOp = _DEC_S_C17D1429___; break; }
					case ('l' << 8) | 'S' : { sOp = _DEC_S_F9ABF008____; break; }
					case ('r' << 8) | 'S' : { sOp = _DEC_S_C81946E4____; break; }
					case ('e' << 8) | 'q' : { sOp = _DEC_S_73591650___; break; }
					case ('n' << 8) | 'e' : { sOp = _DEC_S_952E4B0D___; break; }
					case ('l' << 8) | 't' : { sOp = _DEC_S_FD6D930A__; break; }
					case ('g' << 8) | 't' : { sOp = _DEC_S_1363F226__; break; }
					case ('l' << 8) | 'e' : { sOp = _DEC_S_6A422711___; break; }
					case ('g' << 8) | 'e' : { sOp = _DEC_S_58744593___; break; }
					case ('s' << 8) | 's' : { sOp = _DEC_S_79B990F3____; break; }
					case ('n' << 8) | 't' : { sOp = _DEC_S_9E6BFFD3__; break; }
					case ('a' << 8) | 'a' : { sOp = _DEC_S_500A1426___; break; }
					case ('o' << 8) | 'o' : { sOp = _DEC_S_9BE01912___; break; }
					case ('p' << 8) | 'p' : { sOp = _DEC_S_9B1516D6___; break; }
					case ('m' << 8) | 'm' : { sOp = _DEC_S_242C1465___; break; }
					case ('c' << 8) | 'm' : { sOp = _DEC_S_E0DA836E__; break; }
					case ('p' << 8) | 'm' : { sOp = _DEC_S_55AADE0A____; break; }
					case ('p' << 8) | 't' : { sOp = _DEC_S_A09255BB___; break; }
					case ('c' << 8) | 'l' : { sOp = _DEC_S_5E362439___; break; }
					case ('i' << 8) | 'x' : { sOp = _DEC_S_0D4CBB29___; break; }
					case ('q' << 8) | 'u' : { sOp = _DEC_S_6464C2B0__; break; }
					case ('a' << 8) | 'w' : { sOp = _DEC_S_4242B57F__co_await; break; }
					default : { return false; }
				}
				m_pcCur += 2;
				_sOut = _DEC_S_D7A6A781_operator + sOp;
				return true;
			}

			/**
			 * Parses a substitution (S_, S<seq-id>_, or a standard abbreviation).
			 *
			 * \param _tOut Receives the substituted text.
			 * \param _sLast Receives the name used by a following constructor or destructor.
			 * \param _bFull If true, standard abbreviations expand fully when a constructor or destructor follows.
			 * \return Returns true if the substitution was parsed.
			 **/
			bool													ParseSubstitution( MX_TYPE &_tOut, std::string &_sLast, bool _bFull ) {
				if ( !Consume( 'S' ) ) { return false; }
				const char cPeek = Peek();
				if ( IsDigit( cPeek ) || (cPeek >= 'A' && cPeek <= 'Z') || cPeek == '_' ) {
					size_t sIdx;
					if ( !ParseSeqId( sIdx ) || sIdx >= m_vSubs.size() ) { return false; }
					_tOut = m_vSubs[sIdx];
					if ( _tOut.sParam != SIZE_MAX && !ResolveParam( _tOut.sParam, _tOut ) ) { return false; }
					_sLast = LastComponent( Str( _tOut ) );
					return true;
				}
				++m_pcCur;
				const bool bCtor = true;
				(void)_bFull;
				switch ( cPeek ) {
					case 'a' : {
						_tOut = Plain( _DEC_S_88CE2E57_std__allocator );
						_sLast = _DEC_S_CD7F95AC_allocator;
						return true;
					}
					case 'b' : {
						_tOut = Plain( _DEC_S_651B3175_std__basic_string );
						_sLast = _DEC_S_67DD5968_basic_string;
						return true;
					}
					case 's' : {
						_tOut = Plain( bCtor ? _DEC_S_4E9D252D_std__basic_string_char__std__char_traits_char___std__allocator_char___ : _DEC_S_C508D6F7_std__string );
						_sLast = _DEC_S_67DD5968_basic_string;
						return true;
					}
					case 'i' : {
						_tOut = Plain( bCtor ? _DEC_S_114D4F6F_std__basic_istream_char__std__char_traits_char___ : _DEC_S_4EE10360_std__istream );
						_sLast = _DEC_S_2EF3583A_basic_istream;
						return true;
					}
					case 'o' : {
						_tOut = Plain( bCtor ? _DEC_S_8A9D4FA1_std__basic_ostream_char__std__char_traits_char___ : _DEC_S_2D31365A_std__ostream );
						_sLast = _DEC_S_4D236D00_basic_ostream;
						return true;
					}
					case 'd' : {
						_tOut = Plain( bCtor ? _DEC_S_A0E320D4_std__basic_iostream_char__std__char_traits_char___ : _DEC_S_F8B4C967_std__iostream );
						_sLast = _DEC_S_736A63D6_basic_iostream;
						return true;
					}
					default : { return false; }
				}
			}

			/**
			 * Gets the last component of a qualified name, without template arguments.
			 *
			 * \param _sName The name.
			 * \return Returns the last component.
			 **/
			static std::string										LastComponent( const std::string &_sName ) {
				int iDepth = 0;
				size_t sEnd = _sName.size();
				for ( size_t I = _sName.size(); I-- > 0; ) {
					const char cChar = _sName[I];
					if ( cChar == '>' ) {
						if ( !iDepth ) { sEnd = I; }
						++iDepth;
					}
					else if ( cChar == '<' ) {
						--iDepth;
						if ( !iDepth ) { sEnd = I; }
					}
					else if ( !iDepth && cChar == ':' && I && _sName[I-1] == ':' ) { return _sName.substr( I + 1, sEnd - I - 1 ); }
				}
				return _sName.substr( 0, sEnd );
			}

			/**
			 * Parses a template parameter (T_ or T<number>_).
			 *
			 * \param _tOut Receives the argument the parameter refers to.
			 * \return Returns true if the parameter was parsed.
			 **/
			bool													ParseTemplateParam( MX_TYPE &_tOut ) {
				if ( !Consume( 'T' ) ) { return false; }
				size_t sIdx;
				if ( !ParseSeqId( sIdx ) ) { return false; }
				return ResolveParam( sIdx, _tOut );
			}

			/**
			 * Resolves a template parameter to its argument.
			 *
			 * \param _sIdx The index of the parameter.
			 * \param _tOut Receives the argument.
			 * \return Returns true if the parameter exists.
			 **/
			bool													ResolveParam( size_t _sIdx, MX_TYPE &_tOut ) {
				if ( _sIdx >= m_vTemplateArgs.size() ) { return false; }
				_tOut = m_vTemplateArgs[_sIdx];
				if ( _tOut.bPack ) {
					m_sPackSize = _tOut.vElems.size();
					if ( m_sPackIndex != SIZE_MAX ) {
						if ( m_sPackIndex >= _tOut.vElems.size() ) { return false; }
						MX_TYPE tElem = _tOut.vElems[m_sPackIndex];
						_tOut = tElem;
					}
				}
				_tOut.sParam = _sIdx;
				return true;
			}

			/**
			 * Parses template arguments (I <arg>+ E).
			 *
			 * \param _sOut Receives "<args>".
			 * \param _vArgs Receives the arguments.
			 * \return Returns true if the arguments were parsed.
			 **/
			bool													ParseTemplateArgs( std::string &_sOut, std::vector<MX_TYPE> &_vArgs ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() || !Consume( 'I' ) ) { return false; }
				std::string sText = _DEC_S_FD6D930A__;
				bool bFirst = true;
				while ( !Consume( 'E' ) ) {
					if ( m_pcCur >= m_pcEnd || _vArgs.size() > 256 ) { return false; }
					MX_TYPE tArg;
					if ( !ParseTemplateArg( tArg ) ) { return false; }
					_vArgs.push_back( tArg );
					const std::string sArg = Str( tArg );
					if ( tArg.bPack && sArg.empty() ) { continue; }
					if ( !bFirst ) { sText += _DEC_S_43865999___; }
					sText += sArg;
					bFirst = false;
				}
				if ( sText.size() && sText.back() == '>' ) { sText.push_back( ' ' ); }
				sText.push_back( '>' );
				_sOut = sText;
				return true;
			}

			/**
			 * Parses one template argument.
			 *
			 * \param _tOut Receives the argument.
			 * \return Returns true if the argument was parsed.
			 **/
			bool													ParseTemplateArg( MX_TYPE &_tOut ) {
				if ( Peek() == 'L' ) { return ParseExprPrimary( _tOut ); }
				if ( Peek() == 'X' ) { return false; }
				if ( Consume( 'J' ) ) {
					std::string sText;
					std::vector<MX_TYPE> vElems;
					bool bFirst = true;
					while ( !Consume( 'E' ) ) {
						if ( m_pcCur >= m_pcEnd ) { return false; }
						MX_TYPE tArg;
						if ( !ParseTemplateArg( tArg ) ) { return false; }
						if ( !bFirst ) { sText += _DEC_S_43865999___; }
						sText += Str( tArg );
						bFirst = false;
						vElems.push_back( tArg );
						if ( vElems.size() > 256 ) { return false; }
					}
					_tOut = Plain( sText );
					_tOut.bPack = true;
					_tOut.vElems = vElems;
					return true;
				}
				return ParseType( _tOut );
			}

			/**
			 * Parses a literal (L <type> <value> E or L _Z <encoding> E).
			 *
			 * \param _tOut Receives the literal.
			 * \return Returns true if the literal was parsed.
			 **/
			bool													ParseExprPrimary( MX_TYPE &_tOut ) {
				if ( !Consume( 'L' ) ) { return false; }
				if ( Consume2( '_', 'Z' ) ) {
					std::string sEnc;
					const std::vector<MX_TYPE> vSaved = m_vTemplateArgs;
					if ( !ParseSpecialOrEncoding( sEnc, false ) || !Consume( 'E' ) ) { return false; }
					m_vTemplateArgs = vSaved;
					_tOut = Plain( sEnc );
					return true;
				}
				MX_TYPE tType;
				const char cType = Peek();
				if ( !ParseType( tType ) ) { return false; }
				std::string sValue;
				if ( Consume( 'n' ) ) { sValue.push_back( '-' ); }
				while ( m_pcCur < m_pcEnd && Peek() != 'E' ) { sValue.push_back( *m_pcCur++ ); }
				if ( !Consume( 'E' ) ) { return false; }
				switch ( cType ) {
					case 'i' : {
						_tOut = Plain( sValue );
						return true;
					}
					case 'j' : {
						_tOut = Plain( sValue + _DEC_S_F26D6A3E_u );
						return true;
					}
					case 'l' : {
						_tOut = Plain( sValue + _DEC_S_9606C2FE_l );
						return true;
					}
					case 'm' : {
						_tOut = Plain( sValue + _DEC_S_5795B23F_ul );
						return true;
					}
					case 'x' : {
						_tOut = Plain( sValue + _DEC_S_CC951B27_ll );
						return true;
					}
					case 'y' : {
						_tOut = Plain( sValue + _DEC_S_20377A71_ull );
						return true;
					}
					case 'b' : {
						if ( sValue == _DEC_S_F4DBDF21_0 ) { _tOut = Plain( _DEC_S_2BCD6830_false ); return true; }
						if ( sValue == _DEC_S_83DCEFB7_1 ) { _tOut = Plain( _DEC_S_FDFC4C8D_true ); return true; }
						break;
					}
					default : {}
				}
				_tOut = Plain( _DEC_S_E7B74777__ + Str( tType ) + _DEC_S_90B077E1__ + sValue );
				return true;
			}

			/**
			 * Parses a built-in type.
			 *
			 * \param _tOut Receives the type.
			 * \return Returns true if a built-in type was parsed.
			 **/
			bool													ParseBuiltin( MX_TYPE &_tOut ) {
				std::string sName;
				switch ( Peek() ) {
					case 'v' : { sName = _DEC_S_D27BD9EE_void; break; }
					case 'w' : { sName = _DEC_S_2D25A845_wchar_t; break; }
					case 'b' : { sName = _DEC_S_55813692_bool; break; }
					case 'c' : { sName = _DEC_S_8CFE579F_char; break; }
					case 'a' : { sName = _DEC_S_FA467DC9_signed_char; break; }
					case 'h' : { sName = _DEC_S_F80DFA26_unsigned_char; break; }
					case 's' : { sName = _DEC_S_8F2890A2_short; break; }
					case 't' : { sName = _DEC_S_3DE16827_unsigned_short; break; }
					case 'i' : { sName = _DEC_S_1451DAB1_int; break; }
					case 'j' : { sName = _DEC_S_562EF932_unsigned_int; break; }
					case 'l' : { sName = _DEC_S_3B97A968_long; break; }
					case 'm' : { sName = _DEC_S_4F6404D1_unsigned_long; break; }
					case 'x' : { sName = _DEC_S_40FF8523_long_long; break; }
					case 'y' : { sName = _DEC_S_1EF85FE5_unsigned_long_long; break; }
					case 'n' : { sName = _DEC_S_31C66460___int128; break; }
					case 'o' : { sName = _DEC_S_E8E5AC18_unsigned___int128; break; }
					case 'f' : { sName = _DEC_S_C9A55E95_float; break; }
					case 'd' : { sName = _DEC_S_DAE7F2EF_double; break; }
					case 'e' : { sName = _DEC_S_FBB273AA_long_double; break; }
					case 'g' : { sName = _DEC_S_059A0348___float128; break; }
					case 'z' : { sName = _DEC_S_1A43B61B____; break; }
					case 'D' : {
						switch ( Peek( 1 ) ) {
							case 'n' : { sName = _DEC_S_73A30B18_decltype_nullptr_; break; }
							case 'a' : { sName = _DEC_S_66BA25FA_auto; break; }
							case 'c' : { sName = _DEC_S_640BAE81_decltype_auto_; break; }
							case 's' : { sName = _DEC_S_C19FE7BB_char16_t; break; }
							case 'i' : { sName = _DEC_S_6C9F87EC_char32_t; break; }
							case 'u' : { sName = _DEC_S_E6C2724D_char8_t; break; }
							case 'f' : { sName = _DEC_S_7561475D_decimal32; break; }
							case 'd' : { sName = _DEC_S_E175162D_decimal64; break; }
							case 'e' : { sName = _DEC_S_EC2BCF73_decimal128; break; }
							case 'h' : { sName = _DEC_S_FB5A4121_half; break; }
							default : { return false; }
						}
						m_pcCur += 2;
						_tOut = Plain( sName );
						return true;
					}
					default : { return false; }
				}
				++m_pcCur;
				_tOut = Plain( sName );
				return true;
			}

			/**
			 * Applies a pointer, reference, or rvalue-reference declarator to a type.
			 *
			 * \param _tType The type to modify.
			 * \param _sDecl The declarator ("*", "&", or "&&").
			 **/
			static void												ApplyDeclarator( MX_TYPE &_tType, const std::string &_sDecl ) {
				if ( _tType.sRight.empty() ) {
					_tType.sLeft += _sDecl;
					return;
				}
				if ( _tType.bParen ) {
					_tType.sLeft += _sDecl;
					return;
				}
				_tType.sLeft += _DEC_S_E1E89EA7___ + _sDecl;
				_tType.sRight = _DEC_S_90B077E1__ + _tType.sRight;
				_tType.bParen = true;
			}

			/**
			 * Parses the pattern of a pack expansion (after "Dp") and expands it for each element of the pack it uses.
			 *
			 * \param _tOut Receives the expansion (a pack of the expanded elements).
			 * \return Returns true if the expansion was parsed.
			 **/
			bool													ParsePackExpansion( MX_TYPE &_tOut ) {
				const char * pcStart = m_pcCur;
				const size_t sOldIndex = m_sPackIndex, sOldSize = m_sPackSize;
				m_sPackIndex = SIZE_MAX;
				m_sPackSize = SIZE_MAX;
				MX_TYPE tPattern;
				if ( !ParseType( tPattern ) ) { return false; }
				const char * pcEnd = m_pcCur;
				const size_t sCount = m_sPackSize;
				std::vector<MX_TYPE> vSubs = m_vSubs;
				if ( sCount == SIZE_MAX ) {
					m_sPackIndex = sOldIndex;
					m_sPackSize = sOldSize;
					_tOut = Plain( Str( tPattern ) + _DEC_S_1A43B61B____ );
					return AddSub( _tOut );
				}
				const size_t sSubsBase = m_vSubs.size();
				MX_TYPE tPack;
				tPack.bPack = true;
				std::string sText;
				for ( size_t I = 0; I < sCount; ++I ) {
					m_pcCur = pcStart;
					m_sPackIndex = I;
					MX_TYPE tElem;
					if ( !ParseType( tElem ) || m_pcCur != pcEnd ) { return false; }
					if ( m_vSubs.size() > sSubsBase ) { m_vSubs.resize( sSubsBase ); }
					if ( I ) { sText += _DEC_S_43865999___; }
					sText += Str( tElem );
					tPack.vElems.push_back( tElem );
				}
				m_vSubs = vSubs;
				m_pcCur = pcEnd;
				m_sPackIndex = sOldIndex;
				m_sPackSize = sOldSize;
				tPack.sLeft = sText;
				_tOut = tPack;
				return AddSub( _tOut );
			}

			/**
			 * Parses a type.
			 *
			 * \param _tOut Receives the type.
			 * \return Returns true if the type was parsed.
			 **/
			bool													ParseType( MX_TYPE &_tOut ) {
				MX_DEPTH dDepth( m_ui32Depth );
				if ( !dDepth.Ok() || m_pcCur >= m_pcEnd ) { return false; }
				if ( ParseBuiltin( _tOut ) ) { return true; }
				const char cPeek = Peek();
				switch ( cPeek ) {
					case 'u' : {
						++m_pcCur;
						std::string sName;
						if ( !ParseSourceName( sName ) ) { return false; }
						_tOut = Plain( sName );
						return AddSub( _tOut );
					}
					case 'r' : {}					MX_FALLTHROUGH
					case 'V' : {}					MX_FALLTHROUGH
					case 'K' : {
						bool bR = false, bV = false, bK = false;
						if ( Consume( 'r' ) ) { bR = true; }
						if ( Consume( 'V' ) ) { bV = true; }
						if ( Consume( 'K' ) ) { bK = true; }
						MX_TYPE tInner;
						if ( !ParseType( tInner ) ) { return false; }
						tInner.bPack = false;
						tInner.vElems.clear();
						tInner.ui32Ref = 0;
						tInner.sParam = SIZE_MAX;
						std::string & sTarget = (tInner.bFunc && !tInner.bParen) ? tInner.sRight : tInner.sLeft;
						auto fAppend = [&]( const std::string &_sQual ) {
							if ( sTarget.size() >= _sQual.size() && sTarget.compare( sTarget.size() - _sQual.size(), _sQual.size(), _sQual ) == 0 ) { return; }
							sTarget += _sQual;
						};
						if ( bK ) { fAppend( _DEC_S_1A8A3767__const ); }
						if ( bV ) { fAppend( _DEC_S_FF96D5D2__volatile ); }
						if ( bR ) { fAppend( _DEC_S_4D6F4F3B__restrict ); }
						_tOut = tInner;
						if ( tInner.bFunc && !tInner.bParen ) { return true; }
						return AddSub( _tOut );
					}
					case 'P' : {}					MX_FALLTHROUGH
					case 'R' : {}					MX_FALLTHROUGH
					case 'O' : {
						++m_pcCur;
						MX_TYPE tInner;
						if ( !ParseType( tInner ) ) { return false; }
						tInner.bPack = false;
						tInner.vElems.clear();
						tInner.sParam = SIZE_MAX;
						if ( cPeek != 'P' && tInner.ui32Ref ) {
							if ( cPeek == 'R' && tInner.ui32Ref == 2 && tInner.sRight.empty() && tInner.sLeft.size() >= 2 ) {
								tInner.sLeft.pop_back();
								tInner.ui32Ref = 1;
							}
							_tOut = tInner;
							return AddSub( _tOut );
						}
						ApplyDeclarator( tInner, cPeek == 'P' ? _DEC_S_09B9265B__ : (cPeek == 'R' ? _DEC_S_000F6A70__ : _DEC_S_500A1426___) );
						tInner.ui32Ref = cPeek == 'P' ? 0 : (cPeek == 'R' ? 1 : 2);
						_tOut = tInner;
						return AddSub( _tOut );
					}
					case 'C' : {}					MX_FALLTHROUGH
					case 'G' : {
						++m_pcCur;
						MX_TYPE tInner;
						if ( !ParseType( tInner ) ) { return false; }
						tInner.sLeft += cPeek == 'C' ? _DEC_S_69BBE2C4___Complex : _DEC_S_96F57D8C___Imaginary;
						tInner.sParam = SIZE_MAX;
						_tOut = tInner;
						return AddSub( _tOut );
					}
					case 'F' : {
						++m_pcCur;
						Consume( 'Y' );
						MX_TYPE tRet;
						if ( !ParseType( tRet ) ) { return false; }
						std::string sParams;
						if ( !ParseBareFunctionParams( sParams ) ) { return false; }
						if ( Consume( 'R' ) ) { sParams += _DEC_S_0650B3A0___; }
						else if ( Consume( 'O' ) ) { sParams += _DEC_S_D6DF992B____; }
						if ( !Consume( 'E' ) ) { return false; }
						_tOut = MX_TYPE();
						_tOut.sLeft = Str( tRet );
						_tOut.sRight = sParams;
						_tOut.bFunc = true;
						return AddSub( _tOut );
					}
					case 'A' : {
						++m_pcCur;
						std::string sDim;
						uint64_t ui64Dim;
						if ( ParseNumber( ui64Dim ) ) { sDim = std::to_string( ui64Dim ); }
						if ( !Consume( '_' ) ) { return false; }
						MX_TYPE tElem;
						if ( !ParseType( tElem ) ) { return false; }
						if ( tElem.bFunc ) { return false; }
						_tOut = tElem;
						_tOut.sParam = SIZE_MAX;
						_tOut.ui32Ref = 0;
						if ( tElem.bParen ) { _tOut.sRight = tElem.sRight + _DEC_S_2EBB67F1__ + sDim + _DEC_S_C7D8C2C4__; }
						else { _tOut.sRight = _DEC_S_28E4BE21___ + sDim + _DEC_S_C7D8C2C4__ + (tElem.sRight.size() && tElem.sRight[0] == ' ' ? tElem.sRight.substr( 1 ) : tElem.sRight); }
						return AddSub( _tOut );
					}
					case 'M' : {
						++m_pcCur;
						MX_TYPE tClass, tMember;
						if ( !ParseType( tClass ) || !ParseType( tMember ) ) { return false; }
						tMember.sParam = SIZE_MAX;
						tMember.ui32Ref = 0;
						if ( tMember.bFunc ) {
							_tOut = tMember;
							_tOut.sLeft = tMember.sLeft + _DEC_S_E1E89EA7___ + Str( tClass ) + _DEC_S_28AFAEFB____;
							_tOut.sRight = _DEC_S_90B077E1__ + tMember.sRight;
							_tOut.bParen = true;
						}
						else {
							_tOut = tMember;
							ApplyDeclarator( _tOut, _DEC_S_E96CCF45__ + Str( tClass ) + _DEC_S_28AFAEFB____ );
						}
						return AddSub( _tOut );
					}
					case 'T' : {
						if ( !ParseTemplateParam( _tOut ) ) { return false; }
						if ( !AddSub( _tOut ) ) { return false; }
						if ( Peek() == 'I' ) {
							std::vector<MX_TYPE> vArgs;
							std::string sArgs;
							if ( !ParseTemplateArgs( sArgs, vArgs ) ) { return false; }
							_tOut = Plain( Str( _tOut ) + sArgs );
							return AddSub( _tOut );
						}
						return true;
					}
					case 'S' : {
						if ( Peek( 1 ) == 't' ) { break; }
						std::string sLast;
						if ( !ParseSubstitution( _tOut, sLast, false ) ) { return false; }
						if ( Peek() == 'I' ) {
							std::vector<MX_TYPE> vArgs;
							std::string sArgs;
							if ( !ParseTemplateArgs( sArgs, vArgs ) ) { return false; }
							_tOut = Plain( Str( _tOut ) + sArgs );
							return AddSub( _tOut );
						}
						return true;
					}
					case 'D' : {
						if ( Peek( 1 ) == 'p' ) {
							m_pcCur += 2;
							return ParsePackExpansion( _tOut );
						}
						return false;
					}
					default : {}
				}
				if ( cPeek == 'N' || cPeek == 'Z' || IsDigit( cPeek ) || cPeek == 'S' ) {
					std::string sName, sQuals;
					bool bTemplate = false, bSpecial = false;
					if ( !ParseName( sName, bTemplate, bSpecial, sQuals, false ) ) { return false; }
					_tOut = Plain( sName );
					return AddSub( _tOut );
				}
				return false;
			}
		};

		/** The DbgHelp module, if it was loaded. */
		HMODULE														g_hDbgHelp = NULL;
		/** True once loading DbgHelp has been attempted. */
		bool														g_bDbgHelpTried = false;

	}	// namespace

	// == Functions.
	/**
	 * Demangles a symbol of either supported scheme.
	 *
	 * \param _sName The decorated name.
	 * \param _sResult Receives the readable name.  Unchanged on failure.
	 * \return Returns true if the name was recognized and decoded.
	 **/
	bool CDemangler::Demangle( const std::string &_sName, std::string &_sResult ) {
		if ( _sName.empty() ) { return false; }
		if ( _sName[0] == '?' ) { return DemangleMsvc( _sName, _sResult ); }
		return DemangleItanium( _sName, _sResult );
	}

	/**
	 * Demangles an Itanium-ABI symbol (beginning with _Z or __Z).
	 *
	 * \param _sName The decorated name.
	 * \param _sResult Receives the readable name.  Unchanged on failure.
	 * \return Returns true if the name was recognized and decoded.
	 **/
	bool CDemangler::DemangleItanium( const std::string &_sName, std::string &_sResult ) {
		size_t sStart = 0;
		if ( _sName.size() > 3 && _sName[0] == '_' && _sName[1] == '_' && _sName[2] == 'Z' ) { sStart = 3; }
		else if ( _sName.size() > 2 && _sName[0] == '_' && _sName[1] == 'Z' ) { sStart = 2; }
		else { return false; }
		if ( _sName.size() > 8192 ) { return false; }
		try {
			CItaniumParser ipParser( _sName.data() + sStart, _sName.data() + _sName.size() );
			std::string sOut;
			if ( !ipParser.Parse( sOut ) || sOut.empty() ) { return false; }
			_sResult = sOut;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Demangles a Microsoft Visual C++ symbol (beginning with ?) through DbgHelp.
	 *
	 * \param _sName The decorated name.
	 * \param _sResult Receives the readable name.  Unchanged on failure.
	 * \return Returns true if the name was recognized and decoded.
	 **/
	bool CDemangler::DemangleMsvc( const std::string &_sName, std::string &_sResult ) {
		if ( _sName.size() < 2 || _sName[0] != '?' || _sName.size() > 4096 ) { return false; }
		try {
			if ( !g_bDbgHelpTried ) {
				g_bDbgHelpTried = true;
				g_hDbgHelp = ::LoadLibraryW( _DEC_WS_B88129FD_dbghelp_dll.c_str() );
			}
			if ( !g_hDbgHelp ) { return false; }
			typedef DWORD (WINAPI * PfUnDecorate)( PCSTR, PSTR, DWORD, DWORD );
			PfUnDecorate pfFunc = reinterpret_cast<PfUnDecorate>(::GetProcAddress( g_hDbgHelp, _DEC_S_C3BB12A2_UnDecorateSymbolName.c_str() ));
			if ( !pfFunc ) { return false; }
			std::vector<char> vBuffer( 4096 );
			const DWORD dwLen = pfFunc( _sName.c_str(), vBuffer.data(), DWORD( vBuffer.size() ), 0 );
			if ( !dwLen || dwLen >= vBuffer.size() ) { return false; }
			std::string sOut( vBuffer.data(), dwLen );
			if ( sOut == _sName ) { return false; }
			_sResult = sOut;
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Determines whether a name looks like a decorated C++ name.
	 *
	 * \param _sName The name to check.
	 * \return Returns true if the name uses a supported decoration scheme.
	 **/
	bool CDemangler::IsMangled( const std::string &_sName ) {
		if ( _sName.size() > 1 && _sName[0] == '?' ) { return true; }
		if ( _sName.size() > 2 && _sName[0] == '_' && _sName[1] == 'Z' ) { return true; }
		return _sName.size() > 3 && _sName[0] == '_' && _sName[1] == '_' && _sName[2] == 'Z';
	}

	/**
	 * Releases DbgHelp if it was loaded.
	 **/
	void CDemangler::ShutDown() {
		if ( g_hDbgHelp ) {
			::FreeLibrary( g_hDbgHelp );
			g_hDbgHelp = NULL;
		}
		g_bDbgHelpTried = false;
	}

}	// namespace mx
