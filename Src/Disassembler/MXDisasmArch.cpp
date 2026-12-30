#include "MXDisasmArch.h"
#include "../Strings/MXStringDecoder.h"
#include "MXAssembler6502.h"
#include "MXAssemblerX86.h"
#include "MXDisasm6502.h"
#include "MXDisasm6502Formatter.h"
#include "MXDisasmX86.h"
#include "MXDisasmX86Analysis.h"
#include "MXDisasmX86Formatter.h"
#include "MXLsCode6502.h"
#include "MXLsCodeX86.h"


namespace mx {

	namespace {

		/**
		 * Splits a string at | characters.
		 *
		 * \param _swsText The text.
		 * \param _vParts Receives the parts.
		 **/
		void																SplitNames( const CSecureWString &_swsText, std::vector<CSecureWString> &_vParts ) {
			_vParts.clear();
			CSecureWString swsCur;
			for ( size_t I = 0; I <= _swsText.size(); ++I ) {
				if ( I == _swsText.size() || _swsText[I] == L'|' ) {
					_vParts.push_back( swsCur );
					swsCur.clear();
				}
				else { swsCur.push_back( _swsText[I] ); }
			}
		}

		/**
		 * Makes registers from a list of names.
		 *
		 * \param _swsNames The names, separated by |.
		 * \param _ui16Bits The size of every register, in bits.
		 * \param _vRegisters The registers to which to append.
		 **/
		void																AddRegisters( const CSecureWString &_swsNames, uint16_t _ui16Bits, std::vector<CDisasmArch::MX_REGISTER> &_vRegisters ) {
			std::vector<CSecureWString> vNames;
			SplitNames( _swsNames, vNames );
			for ( const auto & swsName : vNames ) {
				CDisasmArch::MX_REGISTER rReg;
				rReg.swsName = swsName;
				rReg.ui16Bits = _ui16Bits;
				_vRegisters.push_back( rReg );
			}
		}

		/**
		 * Sets the role of a register.
		 *
		 * \param _vRegisters The registers.
		 * \param _sIndex The index of the register.
		 * \param _ui8Role The CDisasmArch::MX_REGISTER_ROLES value.
		 **/
		void																SetRole( std::vector<CDisasmArch::MX_REGISTER> &_vRegisters, size_t _sIndex, uint8_t _ui8Role ) {
			if ( _sIndex < _vRegisters.size() ) { _vRegisters[_sIndex].ui8Role = _ui8Role; }
		}

		/**
		 * Class CDisasmArch6502
		 * \brief The MOS 6502 and the Ricoh 2A03.
		 **/
		class CDisasmArch6502 : public CDisasmArch {
		public :
			CDisasmArch6502( uint32_t _ui32Architecture ) :
				m_ui32Architecture( _ui32Architecture ),
				m_d6Decoder( _ui32Architecture ),
				m_d6fFormatter( _ui32Architecture ),
				m_ll6Lifter( _ui32Architecture ),
				m_a6Assembler( _ui32Architecture ) {
				try {
					AddRegisters( _DEC_WS_3688457A_A_X_Y_SP_PC_P, 8, m_vRegisters );
					m_vRegisters[3].swsAlias = _DEC_WS_2060EFC3_S;
					m_vRegisters[3].ui8Role = MX_RR_STACK_POINTER;
					m_vRegisters[4].ui16Bits = 16;
					m_vRegisters[4].ui8Role = MX_RR_PROGRAM_COUNTER;
					m_vRegisters[5].ui8Role = MX_RR_STATUS;
					const CSecureWString swsFlags = _DEC_WS_448D122B_NV_BDIZC;
					static const uint64_t ui64Status[] = { MX_DSF_NEGATIVE, MX_DSF_OVERFLOW, 0, MX_DSF_BREAK, MX_DSF_DECIMAL, MX_DSF_INTERRUPT, MX_DSF_ZERO, MX_DSF_CARRY };
					for ( size_t I = 0; I < swsFlags.size() && I < std::size( ui64Status ); ++I ) {
						MX_FLAG fFlag;
						fFlag.wcLetter = swsFlags[I];
						fFlag.ui8Bit = uint8_t( 7 - I );
						fFlag.ui64Status = ui64Status[I];
						m_vFlags.push_back( fFlag );
					}
					SplitNames( _DEC_WS_3C56022E_Implied_Accumulator_Immediate_Zero_Page_Zero_Page_X_Zero_Page_Y_Absolute_Absolute_X_Absolute_Y_Indirect__Indirect_X___Indirect__Y_Relative, m_vModes );
					m_swsName = (_ui32Architecture == MX_DA_2A03) ? CSecureWString( _DEC_WS_E3BBB0A3_Ricoh_2A03 ) : CSecureWString( _DEC_WS_CE53BFED_MOS_6502 );
					m_swsDirectives[0] = _DEC_WS_0457230A__byte;
					m_swsDirectives[1] = _DEC_WS_5A66CC75__word;
					m_swsDirectives[2] = _DEC_WS_E75A044B__res;
				}
				catch ( ... ) {}
			}


			// == Functions.
			/**
			 * Gets the translator of the 6502 into LS-code.
			 *
			 * \return Returns the lifter.
			 **/
			virtual const CLsLifter *										Lifter() const override { return &m_ll6Lifter; }

			/**
			 * Gets the assembler of the instruction set.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_a6Assembler; }

			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_6502 or MX_DA_2A03.
			 **/
			virtual uint32_t												Architecture() const override { return m_ui32Architecture; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_d6Decoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_d6fFormatter; }

			/**
			 * Gets the formatting options the listing starts with.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasm6502Formatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the name of the processor.
			 *
			 * \return Returns the name.
			 **/
			virtual CSecureWString											Name() const override { return m_swsName; }

			/**
			 * Gets the size of a code pointer.
			 *
			 * \return Returns 2.
			 **/
			virtual uint32_t												PointerBytes() const override { return 2; }

			/**
			 * Gets the registers shown in the Registers pane.
			 *
			 * \return Returns the registers.
			 **/
			virtual const std::vector<MX_REGISTER> &						Registers() const override { return m_vRegisters; }

			/**
			 * Gets the status flags, from the most significant.
			 *
			 * \return Returns the flags.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register of the decoder.
			 *
			 * \param _ui32Register The register ID of the decoder.
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override { return CDisasm6502Formatter::RegisterName( _ui32Register, _ui8Case ); }

			/**
			 * Describes the addressing mode of an instruction.
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the name of the addressing mode.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				return _diInstruction.ui32Form < m_vModes.size() ? m_vModes[_diInstruction.ui32Form] : CSecureWString();
			}

			/**
			 * Gets the vectors (NMI, reset, and IRQ/BRK).
			 *
			 * \param _vVectors Receives the vectors.
			 **/
			virtual void													Vectors( std::vector<MX_VECTOR> &_vVectors ) const override {
				_vVectors.clear();
				try {
					MX_VECTOR vVec;
					vVec.ui64Address = CDisasm6502::MX_V_RESET;
					vVec.ui8Kind = MX_VK_RESET;
					_vVectors.push_back( vVec );
					vVec.ui64Address = CDisasm6502::MX_V_NMI;
					vVec.ui8Kind = MX_VK_NMI;
					_vVectors.push_back( vVec );
					vVec.ui64Address = CDisasm6502::MX_V_IRQ;
					vVec.ui8Kind = MX_VK_IRQ;
					_vVectors.push_back( vVec );
				}
				catch ( ... ) { _vVectors.clear(); }
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size.
			 * \return Returns .byte or .word.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override { return _ui32Bytes >= 2 ? m_swsDirectives[1] : m_swsDirectives[0]; }

			/**
			 * Makes the text of a run of one repeated byte (.res count, $value).
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = m_swsDirectives[2];
				_wsOperands = std::to_wstring( _ui64Count );
				MX_DIS_TOKEN dtTok;
				dtTok.ui32Length = uint32_t( _wsOperands.size() );
				dtTok.ui8Kind = MX_DTK_IMMEDIATE;
				_vTokens.push_back( dtTok );
				_wsOperands.push_back( L',' );
				_wsOperands.push_back( L' ' );
				dtTok.ui32Start = uint32_t( _wsOperands.size() );
				AppendNumber( _wsOperands, _ui8Value, 2 );
				dtTok.ui32Length = uint32_t( _wsOperands.size() ) - dtTok.ui32Start;
				_vTokens.push_back( dtTok );
			}


		protected :
			// == Members.
			/** The instruction set. */
			uint32_t														m_ui32Architecture;
			/** The decoder. */
			CDisasm6502														m_d6Decoder;
			/** The formatter. */
			CDisasm6502Formatter											m_d6fFormatter;
			/** The translator into LS-code. */
			CLsLifter6502													m_ll6Lifter;
			/** The assembler. */
			CAssembler6502													m_a6Assembler;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags. */
			std::vector<MX_FLAG>											m_vFlags;
			/** The names of the addressing modes. */
			std::vector<CSecureWString>										m_vModes;
			/** The name of the processor. */
			CSecureWString													m_swsName;
			/** The directives (.byte, .word, .res). */
			CSecureWString													m_swsDirectives[3];
		};

		/**
		 * Class CDisasmArchX86
		 * \brief x86 in 16-bit, 32-bit, or 64-bit mode.
		 **/
		class CDisasmArchX86 : public CDisasmArch {
		public :
			CDisasmArchX86( uint32_t _ui32Architecture ) :
				m_ui32Architecture( _ui32Architecture ),
				m_dxDecoder( _ui32Architecture ),
				m_dxfFormatter( _ui32Architecture ),
				m_llxLifter( _ui32Architecture ),
				m_axAssembler( _ui32Architecture ) {
				try {
					size_t sPc, sFlags;
					if ( _ui32Architecture == MX_DA_X86_64 ) {
						AddRegisters( _DEC_WS_2A990FF1_RAX_RBX_RCX_RDX_RSI_RDI_RBP_RSP_R8_R9_R10_R11_R12_R13_R14_R15_RIP, 64, m_vRegisters );
						AddRegisters( _DEC_WS_CAF77C48_RFLAGS, 32, m_vRegisters );
						m_swsName = _DEC_WS_8A9FCA46_x86_64;
					}
					else if ( _ui32Architecture == MX_DA_X86_32 ) {
						AddRegisters( _DEC_WS_8C7E3A84_EAX_EBX_ECX_EDX_ESI_EDI_EBP_ESP_EIP_EFLAGS, 32, m_vRegisters );
						m_swsName = _DEC_WS_30158B66_x86__32_bit_;
					}
					else {
						AddRegisters( _DEC_WS_71A582A1_AX_BX_CX_DX_SI_DI_BP_SP_IP_FLAGS, 16, m_vRegisters );
						m_swsName = _DEC_WS_3C1BD859_x86__16_bit_;
					}
					sPc = m_vRegisters.size() - 2;
					sFlags = m_vRegisters.size() - 1;
					SetRole( m_vRegisters, 6, MX_RR_FRAME_POINTER );
					SetRole( m_vRegisters, 7, MX_RR_STACK_POINTER );
					SetRole( m_vRegisters, sPc, MX_RR_PROGRAM_COUNTER );
					SetRole( m_vRegisters, sFlags, MX_RR_STATUS );
					const size_t sSegs = m_vRegisters.size();
					AddRegisters( _DEC_WS_C7EED916_CS_DS_ES_FS_GS_SS, 16, m_vRegisters );
					for ( size_t I = sSegs; I < m_vRegisters.size(); ++I ) { m_vRegisters[I].ui8Role = MX_RR_SEGMENT; }
					const CSecureWString swsFlags = _DEC_WS_F34C9E70_ODITSZAPC;
					static const uint8_t ui8Bits[] = { 11, 10, 9, 8, 7, 6, 4, 2, 0 };
					static const uint64_t ui64Status[] = { MX_DSF_OVERFLOW, MX_DSF_DIRECTION, MX_DSF_INTERRUPT, MX_DSF_TRAP, MX_DSF_NEGATIVE, MX_DSF_ZERO, MX_DSF_HALF_CARRY, MX_DSF_PARITY, MX_DSF_CARRY };
					for ( size_t I = 0; I < swsFlags.size() && I < std::size( ui8Bits ); ++I ) {
						MX_FLAG fFlag;
						fFlag.wcLetter = swsFlags[I];
						fFlag.ui8Bit = ui8Bits[I];
						fFlag.ui64Status = ui64Status[I];
						m_vFlags.push_back( fFlag );
					}
					SplitNames( _DEC_WS_071F185F_db_dw_dd_dq_dup, m_vDirectives );
					m_swsOperands = _DEC_WS_D0A8FA06__bit_operands__;
					m_swsAddresses = _DEC_WS_F8140BD1__bit_addresses;
				}
				catch ( ... ) {}
			}


			// == Functions.
			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_X86_16, MX_DA_X86_32, or MX_DA_X86_64.
			 **/
			virtual uint32_t												Architecture() const override { return m_ui32Architecture; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_dxDecoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_dxfFormatter; }

			/**
			 * Gets what the analysis needs to know about x86 code (how jump tables look).
			 *
			 * \return Returns the helper.
			 **/
			virtual const CDisasmAnalysis::CHelper *						AnalysisHelper() const override { return &m_dxaAnalysis; }

			/**
			 * Gets the translator of x86 into LS-code.
			 *
			 * \return Returns the lifter.
			 **/
			virtual const CLsLifter *										Lifter() const override { return &m_llxLifter; }

			/**
			 * Gets the assembler of the instruction set.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_axAssembler; }

			/**
			 * Gets the formatting options the listing starts with.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasmX86Formatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the name of the processor.
			 *
			 * \return Returns the name.
			 **/
			virtual CSecureWString											Name() const override { return m_swsName; }

			/**
			 * Gets the size of a code pointer.
			 *
			 * \return Returns 2, 4, or 8.
			 **/
			virtual uint32_t												PointerBytes() const override {
				return m_ui32Architecture == MX_DA_X86_64 ? 8 : (m_ui32Architecture == MX_DA_X86_32 ? 4 : 2);
			}

			/**
			 * Gets the registers shown in the Registers pane.
			 *
			 * \return Returns the registers.
			 **/
			virtual const std::vector<MX_REGISTER> &						Registers() const override { return m_vRegisters; }

			/**
			 * Gets the status flags, from the most significant.
			 *
			 * \return Returns the flags.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register of the decoder.
			 *
			 * \param _ui32Register The register ID of the decoder (CDisasmX86::MX_REGISTERS).
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override { return CDisasmX86Formatter::RegisterName( _ui32Register, _ui8Case ); }

			/**
			 * Describes the operand and address sizes of an instruction.
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the description, such as 32-bit operands, 64-bit addresses.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				CSecureWString swsRet;
				try {
					const uint32_t ui32Os = _diInstruction.ui32Form & 0xFF;
					const uint32_t ui32As = (_diInstruction.ui32Form >> 8) & 0xFF;
					if ( !ui32Os || !ui32As ) { return swsRet; }
					swsRet = std::to_wstring( ui32Os );
					swsRet += m_swsOperands;
					swsRet += std::to_wstring( ui32As );
					swsRet += m_swsAddresses;
				}
				catch ( ... ) { swsRet.clear(); }
				return swsRet;
			}

			/**
			 * Gets the register that a register is part of, in lowercase: ax for rax, eax, ax, al, and ah; si for rsi, esi, si, and sil;
			 *	r8 for r8, r8d, r8w, and r8b; zmm0 for xmm0, ymm0, and zmm0.
			 *
			 * \param _wsRegister The name of a register, in any case.
			 * \return Returns the name of the whole register, in lowercase.
			 **/
			virtual std::wstring											RegisterFamily( const std::wstring &_wsRegister ) const override {
				std::wstring wsName = CDisasmArch::RegisterFamily( _wsRegister );
				try {
					const size_t sLen = wsName.size();
					auto fDigits = [&]( size_t _sFrom, size_t _sTo ) {
						if ( _sFrom >= _sTo ) { return false; }
						for ( size_t I = _sFrom; I < _sTo; ++I ) {
							if ( wsName[I] < L'0' || wsName[I] > L'9' ) { return false; }
						}
						return true;
					};
					auto fBase = [&]( wchar_t _wcA, wchar_t _wcB ) {
						return (_wcA == L's' && _wcB == L'i') || (_wcA == L'd' && _wcB == L'i') || (_wcA == L'b' && _wcB == L'p') || (_wcA == L's' && _wcB == L'p') || (_wcA == L'i' && _wcB == L'p');
					};
					if ( sLen >= 4 && wsName[1] == L'm' && wsName[2] == L'm' && (wsName[0] == L'x' || wsName[0] == L'y' || wsName[0] == L'z') && fDigits( 3, sLen ) ) {
						wsName[0] = L'z';
						return wsName;
					}
					if ( sLen >= 2 && wsName[0] == L'r' && wsName[1] >= L'0' && wsName[1] <= L'9' ) {
						size_t sEnd = sLen;
						if ( wsName[sLen-1] == L'd' || wsName[sLen-1] == L'w' || wsName[sLen-1] == L'b' || wsName[sLen-1] == L'l' ) { --sEnd; }
						if ( fDigits( 1, sEnd ) ) { return wsName.substr( 0, sEnd ); }
						return wsName;
					}
					if ( sLen == 2 && wsName[0] >= L'a' && wsName[0] <= L'd' && (wsName[1] == L'x' || wsName[1] == L'l' || wsName[1] == L'h') ) {
						return std::wstring( { wsName[0], L'x' } );
					}
					if ( sLen == 3 && (wsName[0] == L'r' || wsName[0] == L'e') && wsName[1] >= L'a' && wsName[1] <= L'd' && wsName[2] == L'x' ) {
						return std::wstring( { wsName[1], L'x' } );
					}
					if ( sLen == 2 && fBase( wsName[0], wsName[1] ) ) { return wsName; }
					if ( sLen == 3 && (wsName[0] == L'r' || wsName[0] == L'e') && fBase( wsName[1], wsName[2] ) ) { return wsName.substr( 1 ); }
					if ( sLen == 3 && wsName[2] == L'l' && fBase( wsName[0], wsName[1] ) && wsName[0] != L'i' ) { return wsName.substr( 0, 2 ); }
				}
				catch ( ... ) {}
				return wsName;
			}

			/**
			 * Gets the widths of the columns of the listing.
			 *
			 * \return Returns room for 8 bytes, 12-character mnemonics, and 36-character operands.
			 **/
			virtual MX_COLUMNS												ListingColumns() const override {
				MX_COLUMNS cCols;
				cCols.ui32Bytes = 24;
				cCols.ui32Mnemonic = 12;
				cCols.ui32Operands = 36;
				return cCols;
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size.
			 * \return Returns db, dw, dd, or dq.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override {
				const size_t sIdx = _ui32Bytes >= 8 ? 3 : (_ui32Bytes >= 4 ? 2 : (_ui32Bytes >= 2 ? 1 : 0));
				return sIdx < m_vDirectives.size() ? m_vDirectives[sIdx] : CSecureWString();
			}

			/**
			 * Makes the text of a run of one repeated byte (db count dup (value)).
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = DataDirective( 1 );
				_wsOperands = std::to_wstring( _ui64Count );
				MX_DIS_TOKEN dtTok;
				dtTok.ui32Length = uint32_t( _wsOperands.size() );
				dtTok.ui8Kind = MX_DTK_IMMEDIATE;
				_vTokens.push_back( dtTok );
				_wsOperands.push_back( L' ' );
				MX_DIS_TOKEN dtKey;
				dtKey.ui32Start = uint32_t( _wsOperands.size() );
				if ( m_vDirectives.size() > 4 ) { _wsOperands += m_vDirectives[4]; }
				dtKey.ui32Length = uint32_t( _wsOperands.size() ) - dtKey.ui32Start;
				dtKey.ui8Kind = MX_DTK_KEYWORD;
				_vTokens.push_back( dtKey );
				_wsOperands.push_back( L' ' );
				_wsOperands.push_back( L'(' );
				dtTok.ui32Start = uint32_t( _wsOperands.size() );
				AppendNumber( _wsOperands, _ui8Value, 2 );
				dtTok.ui32Length = uint32_t( _wsOperands.size() ) - dtTok.ui32Start;
				_vTokens.push_back( dtTok );
				_wsOperands.push_back( L')' );
			}


		protected :
			// == Members.
			/** The instruction set. */
			uint32_t														m_ui32Architecture;
			/** The decoder. */
			CDisasmX86														m_dxDecoder;
			/** The formatter. */
			CDisasmX86Formatter												m_dxfFormatter;
			/** The translator into LS-code. */
			CLsLifterX86													m_llxLifter;
			/** The assembler. */
			CAssemblerX86													m_axAssembler;
			/** What the analysis needs to know about x86 code. */
			CDisasmX86Analysis												m_dxaAnalysis;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags. */
			std::vector<MX_FLAG>											m_vFlags;
			/** The name of the processor. */
			CSecureWString													m_swsName;
			/** The directives (db, dw, dd, dq, dup). */
			std::vector<CSecureWString>										m_vDirectives;
			/** The text after the operand size in FormName(). */
			CSecureWString													m_swsOperands;
			/** The text after the address size in FormName(). */
			CSecureWString													m_swsAddresses;
		};

	}	// namespace

	// == Functions.
	/**
	 * Makes the architecture of an instruction set.
	 *
	 * \param _ui32Architecture The MX_DIS_ARCHITECTURE.
	 * \return Returns the architecture, or nullptr if the instruction set is not supported.
	 **/
	std::unique_ptr<CDisasmArch> CDisasmArch::Create( uint32_t _ui32Architecture ) {
		try {
			switch ( _ui32Architecture ) {
				case MX_DA_6502 : {}
				case MX_DA_2A03 : { return std::make_unique<CDisasmArch6502>( _ui32Architecture ); }
				case MX_DA_X86_16 : {}
				case MX_DA_X86_32 : {}
				case MX_DA_X86_64 : { return std::make_unique<CDisasmArchX86>( _ui32Architecture ); }
				default : { return nullptr; }
			}
		}
		catch ( ... ) { return nullptr; }
	}

	/**
	 * Appends a hexadecimal number written the way the instruction set writes numbers ($1F, 1Fh, 0x1F).
	 *
	 * \param _wsDst The text to which to append.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 **/
	void CDisasmArch::AppendNumber( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) const {
		const MX_DIS_FORMAT_OPTIONS dfoOptions = DefaultOptions();
		std::wstring wsDigits;
		AppendHex( wsDigits, _ui64Value, _ui32Digits );
		switch ( dfoOptions.ui8HexStyle ) {
			case MX_DHS_C : {
				_wsDst.push_back( L'0' );
				_wsDst.push_back( L'x' );
				_wsDst += wsDigits;
				break;
			}
			case MX_DHS_SUFFIX_H : {
				if ( !wsDigits.empty() && wsDigits[0] >= L'A' ) { _wsDst.push_back( L'0' ); }
				_wsDst += wsDigits;
				_wsDst.push_back( L'h' );
				break;
			}
			case MX_DHS_AMPERSAND : {
				_wsDst.push_back( L'&' );
				_wsDst += wsDigits;
				break;
			}
			case MX_DHS_NONE : {
				_wsDst += wsDigits;
				break;
			}
			default : {
				_wsDst.push_back( L'$' );
				_wsDst += wsDigits;
				break;
			}
		}
	}

	/**
	 * Gets the register that a register is part of, in lowercase.  By default every register stands alone.
	 *
	 * \param _wsRegister The name of a register, in any case.
	 * \return Returns the name of the whole register, in lowercase.
	 **/
	std::wstring CDisasmArch::RegisterFamily( const std::wstring &_wsRegister ) const {
		std::wstring wsRet;
		try {
			wsRet = _wsRegister;
			for ( auto & wcC : wsRet ) {
				if ( wcC >= L'A' && wcC <= L'Z' ) { wcC = wchar_t( wcC - L'A' + L'a' ); }
			}
		}
		catch ( ... ) { wsRet.clear(); }
		return wsRet;
	}

	/**
	 * Gets the index in Registers() of the register with a role.
	 *
	 * \param _ui8Role The MX_REGISTER_ROLES value.
	 * \return Returns the index, or UINT32_MAX.
	 **/
	uint32_t CDisasmArch::RegisterWithRole( uint8_t _ui8Role ) const {
		const std::vector<MX_REGISTER> & vRegs = Registers();
		for ( size_t I = 0; I < vRegs.size(); ++I ) {
			if ( vRegs[I].ui8Role == _ui8Role ) { return uint32_t( I ); }
		}
		return UINT32_MAX;
	}

	/**
	 * Appends hexadecimal digits.
	 *
	 * \param _wsDst The text to which to append.
	 * \param _ui64Value The value.
	 * \param _ui32Digits The minimum number of digits.
	 **/
	void CDisasmArch::AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits ) {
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

}	// namespace mx
