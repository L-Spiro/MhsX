#include "MXDisasmArch.h"
#include "../Strings/MXStringDecoder.h"
#include "MXAssembler6502.h"
#include "MXAssemblerArm.h"
#include "MXAssemblerMips.h"
#include "MXAssemblerPica200.h"
#include "MXAssemblerPs2Vu.h"
#include "MXAssemblerX86.h"
#include "MXDisasm6502.h"
#include "MXDisasm6502Formatter.h"
#include "MXDisasmArm.h"
#include "MXDisasmArmAnalysis.h"
#include "MXDisasmArmFormatter.h"
#include "MXDisasmMips.h"
#include "MXDisasmMipsAnalysis.h"
#include "MXDisasmMipsFormatter.h"
#include "MXDisasmPica200.h"
#include "MXDisasmPica200Formatter.h"
#include "MXDisasmPs2Vu.h"
#include "MXDisasmPs2VuFormatter.h"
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

		/**
		 * Class CDisasmArchArm
		 * \brief The ARM processors of the 3DS, DS, and Game Boy Advance (ARM and Thumb, chosen per address).
		 */
		class CDisasmArchArm : public CDisasmArch {
		public :
			CDisasmArchArm( uint32_t _ui32Model ) :
				m_ui32Model( _ui32Model <= CDisasmArm::MX_AM_ARMV4T ? _ui32Model : uint32_t( CDisasmArm::MX_AM_ARMV6K ) ),
				m_daDecoder( m_ui32Model ),
				m_aaAssembler( m_ui32Model ) {
				try {
					AddRegisters( _DEC_WS_338F1B1F_R0_R1_R2_R3_R4_R5_R6_R7_R8_R9_R10_R11_R12_SP_LR_PC_CPSR, 32, m_vRegisters );
					if ( m_vRegisters.size() >= 17 ) {
						m_vRegisters[13].swsAlias = _DEC_WS_E9F44568_R13;
						m_vRegisters[14].swsAlias = _DEC_WS_7790D0CB_R14;
						m_vRegisters[15].swsAlias = _DEC_WS_0097E05D_R15;
						m_vRegisters[11].swsAlias = _DEC_WS_8C91AB88_FP;
						m_vRegisters[12].swsAlias = _DEC_WS_0B09B747_IP;
					}
					SetRole( m_vRegisters, CDisasmArm::MX_R_SP, MX_RR_STACK_POINTER );
					SetRole( m_vRegisters, CDisasmArm::MX_R_PC, MX_RR_PROGRAM_COUNTER );
					SetRole( m_vRegisters, CDisasmArm::MX_R_CPSR, MX_RR_STATUS );
					const CSecureWString swsFlags = _DEC_WS_26D05800_NZCVQIFT;
					static const uint8_t ui8Bits[] = { 31, 30, 29, 28, 27, 7, 6, 5 };
					static const uint64_t ui64Status[] = { MX_DSF_NEGATIVE, MX_DSF_ZERO, MX_DSF_CARRY, MX_DSF_OVERFLOW, MX_DSF_SATURATION, MX_DSF_INTERRUPT, MX_DSF_FIQ_MASK, MX_DSF_THUMB };
					for ( size_t I = 0; I < swsFlags.size() && I < std::size( ui8Bits ); ++I ) {
						MX_FLAG fFlag;
						fFlag.wcLetter = swsFlags[I];
						fFlag.ui8Bit = ui8Bits[I];
						fFlag.ui64Status = ui64Status[I];
						m_vFlags.push_back( fFlag );
					}
					SplitNames( _DEC_WS_ABCD6E53_None_Rd__Rn__operand_2_Rd__operand_2_Rn__operand_2_Rd__Rm__shift_Rd__Rm__Rs_Rd__Rm__Rs__Rn_RdLo__RdHi__Rm__Rs_Rd__Rm__Rn_Rd__Rm_Rd__Rm___Rn__Rd___Rn__Rd__Rm___Rn___exclusive__Rd__Rd_1___Rn__Rd__Rm__Rm_1___Rn__Rd__PSR_PSR_fields__operand_Rm_Breakpoint_Supervisor_call_Branch_Load_store__mode_2__Load_store__mode_3__Load_store_doubleword_Preload_Load_store_multiple_Push_pop_Coprocessor_operation_Coprocessor_register_move_Coprocessor_two_register_move_Coprocessor_load_store_Change_processor_state_Set_endianness_Return_from_exception_Store_return_state_Rd__Rn__Rm_Rd__Rn__Rm__multiply__Rd__Rn__Rm__Ra_RdLo__RdHi__Rn__Rm_Extend_Extend_and_add_Pack_halfwords_Saturate_Saturate_halfwords_Reverse_Permanently_undefined_VFP_Vd__Vn__Vm_VFP_Vd__Vm_VFP_compare_with_zero_VFP_convert_VFP_single_to_core_VFP_double_half_to_core_VFP_system_to_core_Core_to_VFP_system_VFP_double_and_two_core_VFP_two_singles_and_two_core_VFP_load_store_VFP_load_store_multiple_VFP_push_pop_Thumb_shift_Thumb_Rd__Rn__Rm_Thumb_Rd__Rn__immediate_Thumb_Rd__immediate_Thumb_data_processing_Thumb_high_registers_Thumb_branch_and_exchange_Thumb_PC_relative_load_Thumb_register_offset_Thumb_immediate_offset_Thumb_SP_relative_Thumb_address_Thumb_SP_adjust_Thumb_push_pop_Thumb_load_store_multiple_Thumb_conditional_branch_Thumb_supervisor_call_Thumb_branch_Thumb_branch_with_link_Thumb_change_processor_state_Thumb_set_endianness_Thumb_extend_reverse_Thumb_no_operands, m_vForms );
					switch ( m_ui32Model ) {
						case CDisasmArm::MX_AM_ARMV5TE : { m_swsName = _DEC_WS_79283B02_ARM946E_S__ARMv5TE__3DS_and_DS_ARM9_; break; }
						case CDisasmArm::MX_AM_ARMV4T : { m_swsName = _DEC_WS_E23B1408_ARM7TDMI__ARMv4T__DS_ARM7__Game_Boy_Advance_; break; }
						default : { m_swsName = _DEC_WS_C306F86F_ARM11_MPCore__ARMv6K_with_VFPv2__3DS_; }
					}
					SplitNames( _DEC_WS_2EA6BA48__byte__hword__word__quad__space, m_vDirectives );
				}
				catch ( ... ) {}
			}


			// == Functions.
			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_ARM_A32.
			 **/
			virtual uint32_t												Architecture() const override { return MX_DA_ARM_A32; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_daDecoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_dafFormatter; }

			/**
			 * Gets the formatting options used by default.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasmArmFormatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the display name.
			 *
			 * \return Returns the name.
			 **/
			virtual CSecureWString											Name() const override { return m_swsName; }

			/**
			 * Gets the size of a code pointer.
			 *
			 * \return Returns 4.
			 **/
			virtual uint32_t												PointerBytes() const override { return 4; }

			/**
			 * Gets the registers shown in the Registers pane.
			 *
			 * \return Returns the registers.
			 **/
			virtual const std::vector<MX_REGISTER> &						Registers() const override { return m_vRegisters; }

			/**
			 * Gets the status flags.
			 *
			 * \return Returns N, Z, C, V, Q, I, F, and T.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register.
			 *
			 * \param _ui32Register The register ID.
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override {
				return CDisasmArmFormatter::RegisterName( _ui32Register, _ui8Case, false );
			}

			/**
			 * Gets the name of the encoding form of an instruction (with Thumb named for Thumb instructions).
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the name.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				const uint32_t ui32Form = _diInstruction.ui32Form & 0xFF;
				return ui32Form < m_vForms.size() ? m_vForms[ui32Form] : CSecureWString();
			}

			/**
			 * Gets knowledge of the instruction set for the analysis.
			 *
			 * \return Returns the helper.
			 **/
			virtual const CDisasmAnalysis::CHelper *						AnalysisHelper() const override { return &m_daaAnalysis; }

			/**
			 * Gets the assembler.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_aaAssembler; }

			/**
			 * Gets the widths of the listing's columns, in characters.
			 *
			 * \return Returns the widths.
			 **/
			virtual MX_COLUMNS												ListingColumns() const override {
				MX_COLUMNS cCols;
				cCols.ui32Bytes = 11;
				cCols.ui32Mnemonic = 10;
				cCols.ui32Operands = 34;
				return cCols;
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size, in bytes.
			 * \return Returns the directive.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override {
				const size_t sIdx = _ui32Bytes >= 8 ? 3 : (_ui32Bytes >= 4 ? 2 : (_ui32Bytes >= 2 ? 1 : 0));
				return sIdx < m_vDirectives.size() ? m_vDirectives[sIdx] : CSecureWString();
			}

			/**
			 * Makes the text of a run of filler bytes.
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The value of each byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = m_vDirectives.size() > 4 ? std::wstring( m_vDirectives[4] ) : std::wstring();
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
			/** The model. */
			uint32_t														m_ui32Model;
			/** The decoder. */
			CDisasmArm														m_daDecoder;
			/** The formatter. */
			CDisasmArmFormatter												m_dafFormatter;
			/** Knowledge of ARM code for the analysis. */
			CDisasmArmAnalysis												m_daaAnalysis;
			/** The assembler. */
			CAssemblerArm													m_aaAssembler;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags. */
			std::vector<MX_FLAG>											m_vFlags;
			/** The names of the forms. */
			std::vector<CSecureWString>										m_vForms;
			/** The name. */
			CSecureWString													m_swsName;
			/** The data directives. */
			std::vector<CSecureWString>										m_vDirectives;
		};

		/**
		 * Class CDisasmArchMips
		 * \brief The R5900 (Emotion Engine) and the R3000A (PlayStation CPU and PlayStation 2 I/O processor).
		 */
		class CDisasmArchMips : public CDisasmArch {
		public :
			CDisasmArchMips( uint32_t _ui32Architecture ) :
				m_ui32Architecture( _ui32Architecture == MX_DA_MIPS_I ? uint32_t( MX_DA_MIPS_I ) : uint32_t( MX_DA_R5900 ) ),
				m_dmDecoder( m_ui32Architecture ),
				m_dmfFormatter( m_ui32Architecture ),
				m_amAssembler( m_ui32Architecture ) {
				try {
					const bool bEe = m_ui32Architecture == MX_DA_R5900;
					AddRegisters( _DEC_WS_C2AC9254_ZERO_AT_V0_V1_A0_A1_A2_A3_T0_T1_T2_T3_T4_T5_T6_T7_S0_S1_S2_S3_S4_S5_S6_S7_T8_T9_K0_K1_GP_SP_FP_RA_PC_HI_LO, bEe ? 64 : 32, m_vRegisters );
					if ( bEe ) { AddRegisters( _DEC_WS_5971072C_HI1_LO1_SA, 64, m_vRegisters ); }
					for ( size_t I = 0; I < 32 && I < m_vRegisters.size(); ++I ) {
						m_vRegisters[I].swsAlias = _DEC_WS_5767DF55_R;
						m_vRegisters[I].swsAlias += std::to_wstring( I );
					}
					SetRole( m_vRegisters, CDisasmMips::MX_R_SP, MX_RR_STACK_POINTER );
					SetRole( m_vRegisters, CDisasmMips::MX_R_FP, MX_RR_FRAME_POINTER );
					SetRole( m_vRegisters, CDisasmMips::MX_R_PC, MX_RR_PROGRAM_COUNTER );
					if ( CDisasmMips::MX_R_PC < m_vRegisters.size() ) { m_vRegisters[CDisasmMips::MX_R_PC].ui16Bits = 32; }
					SplitNames( _DEC_WS_935BD8FA_None_rd__rs__rt_rd__rt__rs_rd__rt__sa_rs__rt__rd___rs__rt_rs_rd_rd__rs_rd__rt__rd___rs_rt__rs__signed_immediate_rt__rs__unsigned_immediate_rt__immediate_rs__rt__branch_rs__branch_rs__signed_immediate_rs__unsigned_immediate_Jump_target_Load_Store_FPU_load_FPU_store_VU0_load_VU0_store_GTE_load_GTE_store_Cache_operation_Prefetch_Code_Trap_COP0_move_Debug_register_Performance_counter_Coprocessor_branch_FPU_move_FPU_control_move_fd__fs__ft_fd__fs_fd__ft_fs__ft_VU0_register_move_VU0_control_move_GTE_data_move_GTE_control_move_GTE_command_VU0_macro_operation, m_vForms );
					m_swsName = bEe ? CSecureWString( _DEC_WS_9D1BBB42_Emotion_Engine__R5900_ ) : CSecureWString( _DEC_WS_F0CAC6B2_MIPS_R3000A__PlayStation__PlayStation_2_IOP_ );
					SplitNames( _DEC_WS_4A1CD606__byte__half__word__dword__space, m_vDirectives );
				}
				catch ( ... ) {}
			}


			// == Functions.
			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_R5900 or MX_DA_MIPS_I.
			 **/
			virtual uint32_t												Architecture() const override { return m_ui32Architecture; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_dmDecoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_dmfFormatter; }

			/**
			 * Gets the formatting options used by default.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasmMipsFormatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the display name.
			 *
			 * \return Returns the name.
			 **/
			virtual CSecureWString											Name() const override { return m_swsName; }

			/**
			 * Gets the size of a code pointer.
			 *
			 * \return Returns 4.
			 **/
			virtual uint32_t												PointerBytes() const override { return 4; }

			/**
			 * Gets the registers shown in the Registers pane.
			 *
			 * \return Returns the registers.
			 **/
			virtual const std::vector<MX_REGISTER> &						Registers() const override { return m_vRegisters; }

			/**
			 * Gets the status flags (MIPS has none).
			 *
			 * \return Returns an empty list.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register.
			 *
			 * \param _ui32Register The register ID.
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override {
				return CDisasmMipsFormatter::RegisterName( _ui32Register, _ui8Case, false, m_ui32Architecture );
			}

			/**
			 * Gets the name of the encoding form of an instruction.
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the name.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				const uint32_t ui32Form = _diInstruction.ui32Form & 0xFF;
				return ui32Form < m_vForms.size() ? m_vForms[ui32Form] : CSecureWString();
			}

			/**
			 * Gets knowledge of the instruction set for the analysis.
			 *
			 * \return Returns the helper.
			 **/
			virtual const CDisasmAnalysis::CHelper *						AnalysisHelper() const override { return &m_dmaAnalysis; }

			/**
			 * Gets the assembler.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_amAssembler; }

			/**
			 * Gets the widths of the listing's columns, in characters.
			 *
			 * \return Returns the widths.
			 **/
			virtual MX_COLUMNS												ListingColumns() const override {
				MX_COLUMNS cCols;
				cCols.ui32Bytes = 11;
				cCols.ui32Mnemonic = 10;
				cCols.ui32Operands = 32;
				return cCols;
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size, in bytes.
			 * \return Returns the directive.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override {
				const size_t sIdx = _ui32Bytes >= 8 ? 3 : (_ui32Bytes >= 4 ? 2 : (_ui32Bytes >= 2 ? 1 : 0));
				return sIdx < m_vDirectives.size() ? m_vDirectives[sIdx] : CSecureWString();
			}

			/**
			 * Makes the text of a run of filler bytes.
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The value of each byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = m_vDirectives.size() > 4 ? std::wstring( m_vDirectives[4] ) : std::wstring();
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
			CDisasmMips														m_dmDecoder;
			/** The formatter. */
			CDisasmMipsFormatter											m_dmfFormatter;
			/** Knowledge of MIPS code for the analysis. */
			CDisasmMipsAnalysis												m_dmaAnalysis;
			/** The assembler. */
			CAssemblerMips													m_amAssembler;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags (none). */
			std::vector<MX_FLAG>											m_vFlags;
			/** The names of the forms. */
			std::vector<CSecureWString>										m_vForms;
			/** The name. */
			CSecureWString													m_swsName;
			/** The data directives. */
			std::vector<CSecureWString>										m_vDirectives;
		};

		/**
		 * Class CDisasmArchPs2Vu
		 * \brief The PlayStation 2 Vector Units in micro mode.
		 */
		class CDisasmArchPs2Vu : public CDisasmArch {
		public :
			CDisasmArchPs2Vu() {
				try {
					AddRegisters( _DEC_WS_14B75F81_PC, 16, m_vRegisters );
					m_vRegisters[0].ui8Role = MX_RR_PROGRAM_COUNTER;
					AddRegisters( _DEC_WS_6B03A8CF_VI00_VI01_VI02_VI03_VI04_VI05_VI06_VI07_VI08_VI09_VI10_VI11_VI12_VI13_VI14_VI15, 16, m_vRegisters );
					AddRegisters( _DEC_WS_7A77FD49_Q_I_P_R, 32, m_vRegisters );
					SplitNames( _DEC_WS_71109A63_None_fd__fs__ft__broadcast__fd__fs__Q_fd__fs__I_fd__fs__ft_ACC__fs__ft__broadcast__ACC__fs__Q_ACC__fs__I_ACC__fs__ft_ft__fs_fs__ftw_LQ_SQ_ILW_ISW_it__is__imm15_it__is__imm5_id__is__it_vi01__imm24_imm24_it_it__imm12_imm12_it__is_Branch_BAL_JR_JALR_it__is__branch_is__branch_ft__fs_ft___is____fs___it____ft_____is__fs_____it__Q__fs__ft_Q__ft_it__fs_ft__is_it___is__ft__R_R__fs_ft__P_is_P__fs_P__fs__field__LOI_CALLMS_CALLMSR, m_vForms );
					m_swsName = _DEC_WS_FECEA77C_PlayStation_2_Vector_Unit__micro_mode_;
					SplitNames( _DEC_WS_4A1CD606__byte__half__word__dword__space, m_vDirectives );
				}
				catch ( ... ) {}
			}


			// == Functions.
			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_PS2_VU.
			 **/
			virtual uint32_t												Architecture() const override { return MX_DA_PS2_VU; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_dvDecoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_dvfFormatter; }

			/**
			 * Gets the formatting options used by default.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasmPs2VuFormatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the display name.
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
			 * Gets the status flags (shown as registers instead).
			 *
			 * \return Returns an empty list.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register.
			 *
			 * \param _ui32Register The register ID.
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override {
				return CDisasmPs2VuFormatter::RegisterName( _ui32Register, -1, _ui8Case );
			}

			/**
			 * Gets the name of the encoding forms of an instruction pair.
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the names of the upper and lower forms.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				CSecureWString swsRet;
				try {
					const uint32_t ui32Up = _diInstruction.ui32Form & 0xFF;
					const uint32_t ui32Low = (_diInstruction.ui32Form >> 8) & 0xFF;
					if ( ui32Up < m_vForms.size() ) { swsRet = m_vForms[ui32Up]; }
					if ( ui32Low < m_vForms.size() && ui32Low ) {
						swsRet.push_back( L' ' );
						swsRet.push_back( wchar_t( 0x00B7 ) );
						swsRet.push_back( L' ' );
						swsRet += m_vForms[ui32Low];
					}
				}
				catch ( ... ) { swsRet.clear(); }
				return swsRet;
			}

			/**
			 * Gets the assembler.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_avAssembler; }

			/**
			 * Gets the widths of the listing's columns, in characters.
			 *
			 * \return Returns the widths.
			 **/
			virtual MX_COLUMNS												ListingColumns() const override {
				MX_COLUMNS cCols;
				cCols.ui32Bytes = 24;
				cCols.ui32Mnemonic = 14;
				cCols.ui32Operands = 62;
				return cCols;
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size, in bytes.
			 * \return Returns the directive.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override {
				const size_t sIdx = _ui32Bytes >= 8 ? 3 : (_ui32Bytes >= 4 ? 2 : (_ui32Bytes >= 2 ? 1 : 0));
				return sIdx < m_vDirectives.size() ? m_vDirectives[sIdx] : CSecureWString();
			}

			/**
			 * Makes the text of a run of filler bytes.
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The value of each byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = m_vDirectives.size() > 4 ? std::wstring( m_vDirectives[4] ) : std::wstring();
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
			/** The decoder. */
			CDisasmPs2Vu													m_dvDecoder;
			/** The formatter. */
			CDisasmPs2VuFormatter											m_dvfFormatter;
			/** The assembler. */
			CAssemblerPs2Vu													m_avAssembler;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags (none). */
			std::vector<MX_FLAG>											m_vFlags;
			/** The names of the forms. */
			std::vector<CSecureWString>										m_vForms;
			/** The name. */
			CSecureWString													m_swsName;
			/** The data directives. */
			std::vector<CSecureWString>										m_vDirectives;
		};

		/**
		 * Class CDisasmArchPica200
		 * \brief The PICA200 shader units of the Nintendo 3DS GPU.
		 */
		class CDisasmArchPica200 : public CDisasmArch {
		public :
			CDisasmArchPica200() {
				try {
					AddRegisters( _DEC_WS_14B75F81_PC, 16, m_vRegisters );
					if ( !m_vRegisters.empty() ) { m_vRegisters[0].ui8Role = MX_RR_PROGRAM_COUNTER; }
					AddRegisters( _DEC_WS_090B55BA_A0X_A0Y_AL, 8, m_vRegisters );
					AddRegisters( _DEC_WS_154BCFF7_CMPX_CMPY, 1, m_vRegisters );
					SplitNames( _DEC_WS_AB64B7A2_None_dst__src1__src2_dst__src1_dst__src1__src2__inverted__a0__src1_src1__x__y__src2_Condition_Call_Conditional_call_Uniform_call_IF__condition__IF__uniform__Loop_Conditional_jump_Uniform_jump_Set_emit_dst__src1__src2__src3_dst__src1__src2__src3__inverted_, m_vForms );
					m_swsName = _DEC_WS_7F990555_PICA200_shader__3DS_GPU_;
					SplitNames( _DEC_WS_2EA6BA48__byte__hword__word__quad__space, m_vDirectives );
				}
				catch ( ... ) {}
			}
			CDisasmArchPica200( const CDisasmArchPica200 & ) = delete;


			// == Operators.
			/**
			 * Copying is not allowed (the parts point at the program's data).
			 *
			 * \return Returns this object.
			 **/
			CDisasmArchPica200 &											operator = ( const CDisasmArchPica200 & ) = delete;


			// == Functions.
			/**
			 * Gets the instruction set.
			 *
			 * \return Returns MX_DA_PICA200.
			 **/
			virtual uint32_t												Architecture() const override { return MX_DA_PICA200; }

			/**
			 * Gets the decoder.
			 *
			 * \return Returns the decoder.
			 **/
			virtual const CDisassemblerBase &								Decoder() const override { return m_dpDecoder; }

			/**
			 * Gets the formatter.
			 *
			 * \return Returns the formatter.
			 **/
			virtual const CDisasmFormatterBase &							Formatter() const override { return m_dpfFormatter; }

			/**
			 * Gets the formatting options used by default.
			 *
			 * \return Returns the options.
			 **/
			virtual MX_DIS_FORMAT_OPTIONS									DefaultOptions() const override {
				MX_DIS_FORMAT_OPTIONS dfoOptions = CDisasmPica200Formatter::DefaultOptions();
				dfoOptions.ui64Flags &= ~uint64_t( MX_DFO_DUMP );
				return dfoOptions;
			}

			/**
			 * Gets the display name.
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
			 * Gets the status flags (none; cmp.x and cmp.y are shown as registers).
			 *
			 * \return Returns an empty list.
			 **/
			virtual const std::vector<MX_FLAG> &							StatusFlags() const override { return m_vFlags; }

			/**
			 * Gets the name of a register.
			 *
			 * \param _ui32Register The register ID.
			 * \param _ui8Case The MX_DIS_CASE.
			 * \return Returns the name.
			 **/
			virtual std::wstring											RegisterName( uint32_t _ui32Register, uint8_t _ui8Case ) const override {
				return CDisasmPica200Formatter::RegisterName( _ui32Register, _ui8Case );
			}

			/**
			 * Gets the name of the encoding form of an instruction.
			 *
			 * \param _diInstruction The instruction.
			 * \return Returns the name.
			 **/
			virtual CSecureWString											FormName( const MX_DIS_INSTRUCTION &_diInstruction ) const override {
				return _diInstruction.ui32Form < m_vForms.size() ? m_vForms[_diInstruction.ui32Form] : CSecureWString();
			}

			/**
			 * Gets the assembler.
			 *
			 * \return Returns the assembler.
			 **/
			virtual const CAssemblerBase *									Assembler() const override { return &m_apAssembler; }

			/**
			 * Gets the widths of the listing's columns, in characters.
			 *
			 * \return Returns the widths.
			 **/
			virtual MX_COLUMNS												ListingColumns() const override {
				MX_COLUMNS cCols;
				cCols.ui32Bytes = 11;
				cCols.ui32Mnemonic = 9;
				cCols.ui32Operands = 44;
				return cCols;
			}

			/**
			 * Gets the directive that defines data of a size.
			 *
			 * \param _ui32Bytes The size, in bytes.
			 * \return Returns the directive.
			 **/
			virtual CSecureWString											DataDirective( uint32_t _ui32Bytes ) const override {
				const size_t sIdx = _ui32Bytes >= 8 ? 3 : (_ui32Bytes >= 4 ? 2 : (_ui32Bytes >= 2 ? 1 : 0));
				return sIdx < m_vDirectives.size() ? m_vDirectives[sIdx] : CSecureWString();
			}

			/**
			 * Makes the text of a run of filler bytes.
			 *
			 * \param _ui64Count The number of bytes.
			 * \param _ui8Value The value of each byte.
			 * \param _wsMnemonic Receives the directive.
			 * \param _wsOperands Receives the operands.
			 * \param _vTokens Receives the tokens of the operands.
			 **/
			virtual void													FillText( uint64_t _ui64Count, uint8_t _ui8Value, std::wstring &_wsMnemonic, std::wstring &_wsOperands, std::vector<MX_DIS_TOKEN> &_vTokens ) const override {
				_wsMnemonic = m_vDirectives.size() > 4 ? std::wstring( m_vDirectives[4] ) : std::wstring();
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

			/**
			 * Gives the decoder, formatter, and assembler the program's operand descriptors and register names.
			 *
			 * \param _dddData The data (copied).
			 **/
			virtual void													SetDecoderData( const MX_DIS_DECODER_DATA &_dddData ) override {
				m_dpDecoder.SetData( nullptr );
				m_dpfFormatter.SetData( nullptr );
				m_apAssembler.SetData( nullptr );
				try {
					m_dddData = _dddData;
				}
				catch ( ... ) {
					m_dddData = MX_DIS_DECODER_DATA();
					return;
				}
				m_dpDecoder.SetData( &m_dddData );
				m_dpfFormatter.SetData( &m_dddData );
				m_apAssembler.SetData( &m_dddData );
			}


		protected :
			// == Members.
			/** The program's data. */
			MX_DIS_DECODER_DATA												m_dddData;
			/** The decoder. */
			CDisasmPica200													m_dpDecoder;
			/** The formatter. */
			CDisasmPica200Formatter											m_dpfFormatter;
			/** The assembler. */
			CAssemblerPica200												m_apAssembler;
			/** The registers. */
			std::vector<MX_REGISTER>										m_vRegisters;
			/** The status flags (none). */
			std::vector<MX_FLAG>											m_vFlags;
			/** The names of the forms. */
			std::vector<CSecureWString>										m_vForms;
			/** The name. */
			CSecureWString													m_swsName;
			/** The data directives. */
			std::vector<CSecureWString>										m_vDirectives;
		};

	}	// namespace

	// == Functions.
	/**
	 * Makes the architecture of an instruction set.
	 *
	 * \param _ui32Architecture The MX_DIS_ARCHITECTURE.
	 * \return Returns the architecture, or nullptr if the instruction set is not supported.
	 **/
	std::unique_ptr<CDisasmArch> CDisasmArch::Create( uint32_t _ui32Architecture, uint32_t _ui32Model ) {
		try {
			switch ( _ui32Architecture ) {
				case MX_DA_ARM_A32 : {}
				case MX_DA_ARM_T16 : { return std::make_unique<CDisasmArchArm>( _ui32Model ); }
				case MX_DA_6502 : {}
				case MX_DA_2A03 : { return std::make_unique<CDisasmArch6502>( _ui32Architecture ); }
				case MX_DA_X86_16 : {}
				case MX_DA_X86_32 : {}
				case MX_DA_X86_64 : { return std::make_unique<CDisasmArchX86>( _ui32Architecture ); }
				case MX_DA_MIPS_I : {}
				case MX_DA_R5900 : { return std::make_unique<CDisasmArchMips>( _ui32Architecture ); }
				case MX_DA_PS2_VU : { return std::make_unique<CDisasmArchPs2Vu>(); }
				case MX_DA_PICA200 : { return std::make_unique<CDisasmArchPica200>(); }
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
