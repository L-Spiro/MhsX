#include "MXLsCode6502.h"
#include "MXDisasm6502.h"


namespace mx {

	namespace {

		/**
		 * Class CLift6502
		 * \brief The state of the translation of one 6502 instruction, with shorthands for its operand, flags, and stack.
		 **/
		class CLift6502 {
		public :
			CLift6502( CLsBuilder &_lbB, const MX_DIS_INSTRUCTION &_diI, bool _bDecimal ) :
				m_lbB( _lbB ),
				m_diI( _diI ),
				m_bDecimal( _bDecimal ) {
				m_ui8Mode = uint8_t( _diI.ui32Form );
				m_ui16Address = uint16_t( _diI.ui64Address );
				m_ui8Lo = _diI.ui8Size > 1 ? _diI.ui8Bytes[1] : 0;
				m_ui8Hi = _diI.ui8Size > 2 ? _diI.ui8Bytes[2] : 0;
			}


			// == Members.
			/** The builder. */
			CLsBuilder &													m_lbB;
			/** The instruction. */
			const MX_DIS_INSTRUCTION &										m_diI;
			/** True if ADC and SBC honor the decimal flag. */
			bool															m_bDecimal;
			/** The addressing mode. */
			uint8_t															m_ui8Mode = 0;
			/** The address of the instruction. */
			uint16_t														m_ui16Address = 0;
			/** The first operand byte. */
			uint8_t															m_ui8Lo = 0;
			/** The second operand byte. */
			uint8_t															m_ui8Hi = 0;
			/** The address of the memory operand (a constant for fixed addresses). */
			CLsCode::MX_VARNODE												m_vEa;
			/** True if the memory operand is at a fixed address. */
			bool															m_bFixed = false;


			// == Functions.
			/**
			 * Gets a register.
			 *
			 * \param _ui32Offset The CLsLifter6502::MX_REGISTER_OFFSETS value.
			 * \return Returns the varnode.
			 **/
			static CLsCode::MX_VARNODE										R( uint32_t _ui32Offset ) { return CLsCode::Reg( _ui32Offset, _ui32Offset == CLsLifter6502::MX_RO_PC ? 2 : 1 ); }

			/**
			 * Makes a 1-byte constant.
			 *
			 * \param _ui64V The value.
			 * \return Returns the varnode.
			 **/
			static CLsCode::MX_VARNODE										K( uint64_t _ui64V ) { return CLsCode::Const( _ui64V, 1 ); }

			/**
			 * Makes a 2-byte constant.
			 *
			 * \param _ui64V The value.
			 * \return Returns the varnode.
			 **/
			static CLsCode::MX_VARNODE										K2( uint64_t _ui64V ) { return CLsCode::Const( _ui64V, 2 ); }

			/**
			 * Zero-extends a byte to 2 bytes.
			 *
			 * \param _vV The byte.
			 * \return Returns the 2-byte value.
			 **/
			CLsCode::MX_VARNODE												Z2( const CLsCode::MX_VARNODE &_vV ) { return m_lbB.Unary( CLsCode::MX_LO_INT_ZEXT, 2, _vV ); }

			/**
			 * Makes a 2-byte address from a high and a low byte.
			 *
			 * \param _vHi The high byte.
			 * \param _vLo The low byte.
			 * \return Returns the address.
			 **/
			CLsCode::MX_VARNODE												Word( const CLsCode::MX_VARNODE &_vHi, const CLsCode::MX_VARNODE &_vLo ) { return m_lbB.Binary( CLsCode::MX_LO_PIECE, 2, _vHi, _vLo ); }

			/**
			 * Reads a byte of the zero page (a fixed address).
			 *
			 * \param _ui8Zp The address.
			 * \return Returns the varnode.
			 **/
			static CLsCode::MX_VARNODE										Zp( uint8_t _ui8Zp ) { return CLsCode::Ram( _ui8Zp, 1 ); }

			/**
			 * Computes the address of the memory operand.
			 **/
			void															Address() {
				const uint16_t ui16Abs = uint16_t( m_ui8Lo | (m_ui8Hi << 8) );
				m_bFixed = false;
				switch ( m_ui8Mode ) {
					case CDisasm6502::MX_A_ZP : {
						m_bFixed = true;
						m_vEa = K2( m_ui8Lo );
						break;
					}
					case CDisasm6502::MX_A_ABS : {
						m_bFixed = true;
						m_vEa = K2( ui16Abs );
						break;
					}
					case CDisasm6502::MX_A_ZPX : {}
					case CDisasm6502::MX_A_ZPY : {
						const CLsCode::MX_VARNODE vSum = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, K( m_ui8Lo ), R( m_ui8Mode == CDisasm6502::MX_A_ZPX ? CLsLifter6502::MX_RO_X : CLsLifter6502::MX_RO_Y ) );
						m_vEa = Z2( vSum );
						break;
					}
					case CDisasm6502::MX_A_ABX : {}
					case CDisasm6502::MX_A_ABY : {
						m_vEa = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, K2( ui16Abs ), Z2( R( m_ui8Mode == CDisasm6502::MX_A_ABX ? CLsLifter6502::MX_RO_X : CLsLifter6502::MX_RO_Y ) ) );
						break;
					}
					case CDisasm6502::MX_A_IZX : {
						const CLsCode::MX_VARNODE vPtr = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, K( m_ui8Lo ), R( CLsLifter6502::MX_RO_X ) );
						const CLsCode::MX_VARNODE vPtr1 = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, vPtr, K( 1 ) );
						const CLsCode::MX_VARNODE vLo = m_lbB.Load( 1, Z2( vPtr ) );
						const CLsCode::MX_VARNODE vHi = m_lbB.Load( 1, Z2( vPtr1 ) );
						m_vEa = Word( vHi, vLo );
						break;
					}
					case CDisasm6502::MX_A_IZY : {
						m_vEa = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, Pointer(), Z2( R( CLsLifter6502::MX_RO_Y ) ) );
						break;
					}
					default : {}
				}
			}

			/**
			 * Reads the pointer of the (zp),Y mode.
			 *
			 * \return Returns the 2-byte pointer.
			 **/
			CLsCode::MX_VARNODE												Pointer() {
				return Word( Zp( uint8_t( m_ui8Lo + 1 ) ), Zp( m_ui8Lo ) );
			}

			/**
			 * Reads the operand.
			 *
			 * \return Returns the byte.
			 **/
			CLsCode::MX_VARNODE												Read() {
				switch ( m_ui8Mode ) {
					case CDisasm6502::MX_A_IMM : { return K( m_ui8Lo ); }
					case CDisasm6502::MX_A_ACC : { return R( CLsLifter6502::MX_RO_A ); }
					default : {
						if ( m_bFixed ) { return CLsCode::Ram( m_vEa.ui64Offset, 1 ); }
						return m_lbB.Load( 1, m_vEa );
					}
				}
			}

			/**
			 * Writes the operand.
			 *
			 * \param _vV The byte.
			 **/
			void															Write( const CLsCode::MX_VARNODE &_vV ) {
				if ( m_ui8Mode == CDisasm6502::MX_A_ACC ) { m_lbB.Copy( R( CLsLifter6502::MX_RO_A ), _vV ); }
				else if ( m_bFixed ) { m_lbB.Copy( CLsCode::Ram( m_vEa.ui64Offset, 1 ), _vV ); }
				else { m_lbB.Store( m_vEa, _vV ); }
			}

			/**
			 * Sets N and Z from a byte.
			 *
			 * \param _vV The byte.
			 **/
			void															Nz( const CLsCode::MX_VARNODE &_vV ) {
				m_lbB.Op( CLsCode::MX_LO_INT_EQUAL, R( CLsLifter6502::MX_RO_Z ), _vV, K( 0 ) );
				m_lbB.Op( CLsCode::MX_LO_INT_SLESS, R( CLsLifter6502::MX_RO_N ), _vV, K( 0 ) );
			}

			/**
			 * Copies a value into a new temporary (so that it survives later writes to its source).
			 *
			 * \param _vV The value.
			 * \return Returns the temporary.
			 **/
			CLsCode::MX_VARNODE												Keep( const CLsCode::MX_VARNODE &_vV ) {
				if ( _vV.ui8Space == CLsCode::MX_LS_CONSTANT || _vV.ui8Space == CLsCode::MX_LS_TEMP ) { return _vV; }
				return m_lbB.Unary( CLsCode::MX_LO_COPY, _vV.ui32Size, _vV );
			}

			/**
			 * Chooses between two values.
			 *
			 * \param _vCond The condition (0 or 1).
			 * \param _vYes The value if the condition is 1.
			 * \param _vNo The value if the condition is 0.
			 * \return Returns the chosen value.
			 **/
			CLsCode::MX_VARNODE												Select( const CLsCode::MX_VARNODE &_vCond, const CLsCode::MX_VARNODE &_vYes, const CLsCode::MX_VARNODE &_vNo ) {
				const uint32_t ui32S = _vYes.ui32Size;
				const CLsCode::MX_VARNODE vC = ui32S == 1 ? _vCond : m_lbB.Unary( CLsCode::MX_LO_INT_ZEXT, ui32S, _vCond );
				const CLsCode::MX_VARNODE vDiff = m_lbB.Binary( CLsCode::MX_LO_INT_SUB, ui32S, _vYes, _vNo );
				const CLsCode::MX_VARNODE vPart = m_lbB.Binary( CLsCode::MX_LO_INT_MULT, ui32S, vC, vDiff );
				return m_lbB.Binary( CLsCode::MX_LO_INT_ADD, ui32S, _vNo, vPart );
			}

			/**
			 * Tests a bit of a value.
			 *
			 * \param _vV The value.
			 * \param _ui64Mask The bit.
			 * \return Returns 1 if the bit is set, otherwise 0.
			 **/
			CLsCode::MX_VARNODE												Bit( const CLsCode::MX_VARNODE &_vV, uint64_t _ui64Mask ) {
				const CLsCode::MX_VARNODE vAnd = m_lbB.Binary( CLsCode::MX_LO_INT_AND, _vV.ui32Size, _vV, CLsCode::Const( _ui64Mask, _vV.ui32Size ) );
				return m_lbB.Binary( CLsCode::MX_LO_INT_NOTEQUAL, 1, vAnd, CLsCode::Const( 0, _vV.ui32Size ) );
			}

			/**
			 * Pushes a byte.
			 *
			 * \param _vV The byte.
			 **/
			void															Push( const CLsCode::MX_VARNODE &_vV ) {
				m_lbB.Store( Word( K( 1 ), R( CLsLifter6502::MX_RO_S ) ), _vV );
				m_lbB.Op( CLsCode::MX_LO_INT_SUB, R( CLsLifter6502::MX_RO_S ), R( CLsLifter6502::MX_RO_S ), K( 1 ) );
			}

			/**
			 * Pulls a byte.
			 *
			 * \return Returns the byte.
			 **/
			CLsCode::MX_VARNODE												Pull() {
				m_lbB.Op( CLsCode::MX_LO_INT_ADD, R( CLsLifter6502::MX_RO_S ), R( CLsLifter6502::MX_RO_S ), K( 1 ) );
				return m_lbB.Load( 1, Word( K( 1 ), R( CLsLifter6502::MX_RO_S ) ) );
			}

			/**
			 * Makes the status register from the flags.
			 *
			 * \param _ui8Fixed The bits that are always set (0x20, with 0x10 for BRK and PHP).
			 * \return Returns the byte.
			 **/
			CLsCode::MX_VARNODE												Status( uint8_t _ui8Fixed ) {
				CLsCode::MX_VARNODE vP = K( _ui8Fixed );
				const uint32_t ui32Flags[6] = { CLsLifter6502::MX_RO_C, CLsLifter6502::MX_RO_Z, CLsLifter6502::MX_RO_I, CLsLifter6502::MX_RO_D, CLsLifter6502::MX_RO_V, CLsLifter6502::MX_RO_N };
				const uint8_t ui8Shift[6] = { 0, 1, 2, 3, 6, 7 };
				for ( size_t I = 0; I < 6; ++I ) {
					const CLsCode::MX_VARNODE vBit = ui8Shift[I] ? m_lbB.Binary( CLsCode::MX_LO_INT_LEFT, 1, R( ui32Flags[I] ), K( ui8Shift[I] ) ) : R( ui32Flags[I] );
					vP = m_lbB.Binary( CLsCode::MX_LO_INT_OR, 1, vP, vBit );
				}
				return vP;
			}

			/**
			 * Sets the flags from a status byte.
			 *
			 * \param _vP The byte.
			 **/
			void															SetStatus( const CLsCode::MX_VARNODE &_vP ) {
				const uint32_t ui32Flags[6] = { CLsLifter6502::MX_RO_C, CLsLifter6502::MX_RO_Z, CLsLifter6502::MX_RO_I, CLsLifter6502::MX_RO_D, CLsLifter6502::MX_RO_V, CLsLifter6502::MX_RO_N };
				const uint8_t ui8Shift[6] = { 0, 1, 2, 3, 6, 7 };
				for ( size_t I = 0; I < 6; ++I ) {
					const CLsCode::MX_VARNODE vSh = ui8Shift[I] ? m_lbB.Binary( CLsCode::MX_LO_INT_RIGHT, 1, _vP, K( ui8Shift[I] ) ) : _vP;
					m_lbB.Op( CLsCode::MX_LO_INT_AND, R( ui32Flags[I] ), vSh, K( 1 ) );
				}
			}

			/**
			 * Adds a byte and the carry to A (ADC), in decimal when the 6502 is in decimal mode.
			 *
			 * \param _vM The byte.
			 **/
			void															Adc( const CLsCode::MX_VARNODE &_vM ) {
				const CLsCode::MX_VARNODE vA = R( CLsLifter6502::MX_RO_A ), vC = R( CLsLifter6502::MX_RO_C );
				const size_t sDec = m_lbB.Label(), sEnd = m_lbB.Label();
				if ( m_bDecimal ) { m_lbB.GotoIf( sDec, R( CLsLifter6502::MX_RO_D ) ); }
				const CLsCode::MX_VARNODE vSum = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, Z2( vA ), Z2( _vM ) ), Z2( vC ) );
				const CLsCode::MX_VARNODE vRes = m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, 1, vSum, K( 0 ) );
				const CLsCode::MX_VARNODE vOv = m_lbB.Binary( CLsCode::MX_LO_INT_AND, 1, m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 1, vA, vRes ), m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 1, _vM, vRes ) );
				m_lbB.Op( CLsCode::MX_LO_INT_SLESS, R( CLsLifter6502::MX_RO_V ), vOv, K( 0 ) );
				m_lbB.Op( CLsCode::MX_LO_INT_LESS, vC, K2( 0xFF ), vSum );
				m_lbB.Copy( vA, vRes );
				Nz( vA );
				if ( !m_bDecimal ) { return; }
				m_lbB.Goto( sEnd );
				m_lbB.Bind( sDec );
				const CLsCode::MX_VARNODE vA2 = Z2( vA ), vM2 = Z2( _vM ), vC2 = Z2( vC );
				CLsCode::MX_VARNODE vLo = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2,
					m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vA2, K2( 0x0F ) ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vM2, K2( 0x0F ) ) ), vC2 );
				vLo = Select( m_lbB.Binary( CLsCode::MX_LO_INT_LESS, 1, K2( 9 ), vLo ), m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, vLo, K2( 6 ) ), vLo );
				const CLsCode::MX_VARNODE vHigh = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vA2, K2( 0xF0 ) ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vM2, K2( 0xF0 ) ) );
				CLsCode::MX_VARNODE vTmp = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vLo, K2( 0x0F ) ), vHigh );
				vTmp = Select( m_lbB.Binary( CLsCode::MX_LO_INT_LESS, 1, K2( 0x0F ), vLo ), m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, vTmp, K2( 0x10 ) ), vTmp );
				const CLsCode::MX_VARNODE vBin = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, vA, _vM ), vC );
				m_lbB.Op( CLsCode::MX_LO_INT_EQUAL, R( CLsLifter6502::MX_RO_Z ), vBin, K( 0 ) );
				m_lbB.Copy( R( CLsLifter6502::MX_RO_N ), Bit( vTmp, 0x80 ) );
				const CLsCode::MX_VARNODE vV1 = Bit( m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 2, vA2, vTmp ), 0x80 );
				const CLsCode::MX_VARNODE vV2 = m_lbB.Binary( CLsCode::MX_LO_BOOL_NOT, 1, Bit( m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 2, vA2, vM2 ), 0x80 ), CLsCode::MX_VARNODE() );
				m_lbB.Op( CLsCode::MX_LO_BOOL_AND, R( CLsLifter6502::MX_RO_V ), vV1, vV2 );
				vTmp = Select( m_lbB.Binary( CLsCode::MX_LO_INT_LESS, 1, K2( 0x90 ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vTmp, K2( 0x1F0 ) ) ), m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, vTmp, K2( 0x60 ) ), vTmp );
				m_lbB.Op( CLsCode::MX_LO_INT_LESS, vC, K2( 0xF0 ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vTmp, K2( 0xFF0 ) ) );
				m_lbB.Op( CLsCode::MX_LO_SUBPIECE, vA, vTmp, K( 0 ) );
				m_lbB.Bind( sEnd );
			}

			/**
			 * Subtracts a byte and the borrow from A (SBC), in decimal when the 6502 is in decimal mode.
			 *
			 * \param _vM The byte.
			 **/
			void															Sbc( const CLsCode::MX_VARNODE &_vM ) {
				const CLsCode::MX_VARNODE vA = R( CLsLifter6502::MX_RO_A ), vC = R( CLsLifter6502::MX_RO_C );
				const CLsCode::MX_VARNODE vA0 = Keep( vA ), vC0 = Keep( vC );
				const CLsCode::MX_VARNODE vNotM = m_lbB.Unary( CLsCode::MX_LO_INT_NOT, 1, _vM );
				const CLsCode::MX_VARNODE vSum = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, Z2( vA0 ), Z2( vNotM ) ), Z2( vC0 ) );
				const CLsCode::MX_VARNODE vRes = m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, 1, vSum, K( 0 ) );
				const CLsCode::MX_VARNODE vOv = m_lbB.Binary( CLsCode::MX_LO_INT_AND, 1, m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 1, vA0, vRes ), m_lbB.Binary( CLsCode::MX_LO_INT_XOR, 1, vNotM, vRes ) );
				m_lbB.Op( CLsCode::MX_LO_INT_SLESS, R( CLsLifter6502::MX_RO_V ), vOv, K( 0 ) );
				m_lbB.Op( CLsCode::MX_LO_INT_LESS, vC, K2( 0xFF ), vSum );
				m_lbB.Copy( vA, vRes );
				Nz( vA );
				if ( !m_bDecimal ) { return; }
				const size_t sEnd = m_lbB.Label();
				m_lbB.GotoIf( sEnd, m_lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, R( CLsLifter6502::MX_RO_D ) ) );
				const CLsCode::MX_VARNODE vA2 = Z2( vA0 ), vM2 = Z2( _vM ), vC2 = Z2( vC0 );
				CLsCode::MX_VARNODE vLo = m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2,
					m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vA2, K2( 0x0F ) ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vM2, K2( 0x0F ) ) ), vC2 ), K2( 1 ) );
				const CLsCode::MX_VARNODE vLoNeg = m_lbB.Binary( CLsCode::MX_LO_INT_SLESS, 1, vLo, K2( 0 ) );
				const CLsCode::MX_VARNODE vLoFix = m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2, m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2, vLo, K2( 6 ) ), K2( 0x0F ) ), K2( 0x10 ) );
				vLo = Select( vLoNeg, vLoFix, vLo );
				CLsCode::MX_VARNODE vTmp = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2,
					m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vA2, K2( 0xF0 ) ), m_lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vM2, K2( 0xF0 ) ) ), vLo );
				vTmp = Select( m_lbB.Binary( CLsCode::MX_LO_INT_SLESS, 1, vTmp, K2( 0 ) ), m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 2, vTmp, K2( 0x60 ) ), vTmp );
				m_lbB.Op( CLsCode::MX_LO_SUBPIECE, vA, vTmp, K( 0 ) );
				m_lbB.Bind( sEnd );
			}

			/**
			 * Compares a register with a byte (CMP, CPX, CPY).
			 *
			 * \param _vReg The register.
			 * \param _vM The byte.
			 **/
			void															Compare( const CLsCode::MX_VARNODE &_vReg, const CLsCode::MX_VARNODE &_vM ) {
				const CLsCode::MX_VARNODE vRes = m_lbB.Binary( CLsCode::MX_LO_INT_SUB, 1, _vReg, _vM );
				m_lbB.Op( CLsCode::MX_LO_INT_LESSEQUAL, R( CLsLifter6502::MX_RO_C ), _vM, _vReg );
				Nz( vRes );
			}

			/**
			 * Shifts or rotates a byte, setting C, N, and Z.
			 *
			 * \param _ui32Mnemonic CDisasm6502::MX_M_ASL, MX_M_LSR, MX_M_ROL, or MX_M_ROR.
			 * \param _vV The byte.
			 * \return Returns the result.
			 **/
			CLsCode::MX_VARNODE												Shift( uint32_t _ui32Mnemonic, const CLsCode::MX_VARNODE &_vV ) {
				const CLsCode::MX_VARNODE vC = R( CLsLifter6502::MX_RO_C );
				const bool bLeft = _ui32Mnemonic == CDisasm6502::MX_M_ASL || _ui32Mnemonic == CDisasm6502::MX_M_ROL;
				const bool bRotate = _ui32Mnemonic == CDisasm6502::MX_M_ROL || _ui32Mnemonic == CDisasm6502::MX_M_ROR;
				const CLsCode::MX_VARNODE vOut = bLeft ? m_lbB.Binary( CLsCode::MX_LO_INT_SLESS, 1, _vV, K( 0 ) ) : m_lbB.Binary( CLsCode::MX_LO_INT_AND, 1, _vV, K( 1 ) );
				CLsCode::MX_VARNODE vRes = m_lbB.Binary( bLeft ? CLsCode::MX_LO_INT_LEFT : CLsCode::MX_LO_INT_RIGHT, 1, _vV, K( 1 ) );
				if ( bRotate ) {
					const CLsCode::MX_VARNODE vIn = bLeft ? vC : m_lbB.Binary( CLsCode::MX_LO_INT_LEFT, 1, vC, K( 7 ) );
					vRes = m_lbB.Binary( CLsCode::MX_LO_INT_OR, 1, vRes, vIn );
				}
				m_lbB.Copy( vC, vOut );
				Nz( vRes );
				return vRes;
			}

			/**
			 * Stores a register ANDed with the high byte of the base address plus 1 (SHA, SHX, SHY, TAS), replacing the high byte of the
			 *	address with the value when indexing crosses a page.
			 *
			 * \param _vValue The register (or registers ANDed).
			 * \param _vBase The base address.
			 * \param _vIndex The index register.
			 **/
			void															StoreHigh( const CLsCode::MX_VARNODE &_vValue, const CLsCode::MX_VARNODE &_vBase, const CLsCode::MX_VARNODE &_vIndex ) {
				const CLsCode::MX_VARNODE vH = m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, 1, _vBase, K( 1 ) );
				const CLsCode::MX_VARNODE vVal = m_lbB.Binary( CLsCode::MX_LO_INT_AND, 1, _vValue, m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, vH, K( 1 ) ) );
				const CLsCode::MX_VARNODE vEa = m_lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, _vBase, Z2( _vIndex ) );
				const CLsCode::MX_VARNODE vEaHi = m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, 1, vEa, K( 1 ) );
				const CLsCode::MX_VARNODE vCross = m_lbB.Binary( CLsCode::MX_LO_INT_NOTEQUAL, 1, vEaHi, vH );
				const CLsCode::MX_VARNODE vHi = Select( vCross, vVal, vEaHi );
				m_lbB.Store( Word( vHi, m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, 1, vEa, K( 0 ) ) ), vVal );
			}
		};

	}	// namespace


	CLsLifter6502::CLsLifter6502( uint32_t _ui32Architecture ) :
		m_bDecimal( _ui32Architecture == MX_DA_6502 ) {
		struct MX_DEF {
			wchar_t															wcName[3];
			uint32_t														ui32Offset;
			uint32_t														ui32Size;
			uint32_t														ui32Id;
			uint8_t															ui8Role;
		};
		const MX_DEF dDefs[] = {
			{ { L'A', 0, 0 }, MX_RO_A, 1, CDisasm6502::MX_R_A, CLsCode::MX_RR_GENERAL },
			{ { L'X', 0, 0 }, MX_RO_X, 1, CDisasm6502::MX_R_X, CLsCode::MX_RR_GENERAL },
			{ { L'Y', 0, 0 }, MX_RO_Y, 1, CDisasm6502::MX_R_Y, CLsCode::MX_RR_GENERAL },
			{ { L'S', 0, 0 }, MX_RO_S, 1, CDisasm6502::MX_R_S, CLsCode::MX_RR_STACK_POINTER },
			{ { L'P', L'C', 0 }, MX_RO_PC, 2, CDisasm6502::MX_R_PC, CLsCode::MX_RR_PROGRAM_COUNTER },
			{ { L'C', 0, 0 }, MX_RO_C, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_FLAG },
			{ { L'Z', 0, 0 }, MX_RO_Z, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_FLAG },
			{ { L'I', 0, 0 }, MX_RO_I, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_SYSTEM },
			{ { L'D', 0, 0 }, MX_RO_D, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_SYSTEM },
			{ { L'V', 0, 0 }, MX_RO_V, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_FLAG },
			{ { L'N', 0, 0 }, MX_RO_N, 1, CLsCode::MX_LS_NO_ID, CLsCode::MX_RR_FLAG },
		};
		for ( const auto & dDef : dDefs ) {
			CLsCode::MX_REGISTER rReg;
			rReg.wsName = dDef.wcName;
			rReg.ui64Offset = dDef.ui32Offset;
			rReg.ui32Size = dDef.ui32Size;
			rReg.ui32Id = dDef.ui32Id;
			rReg.ui8Role = dDef.ui8Role;
			m_vRegisters.push_back( rReg );
		}
	}

	/**
	 * Translates an instruction.
	 *
	 * \param _diInstruction The instruction, decoded at MX_DDL_FULL.
	 * \param _tTranslation Receives the translation.
	 * \return Returns false if the instruction is not valid.
	 **/
	bool CLsLifter6502::Lift( const MX_DIS_INSTRUCTION &_diInstruction, CLsCode::MX_TRANSLATION &_tTranslation ) const {
		CLsBuilder lbB( _tTranslation, _diInstruction.ui64Address, _diInstruction.ui64NextAddress & 0xFFFF );
		if ( !_diInstruction.ui8Size || (_diInstruction.ui32Architecture != MX_DA_6502 && _diInstruction.ui32Architecture != MX_DA_2A03) ) { return false; }
		CLift6502 lL( lbB, _diInstruction, m_bDecimal );
		auto R = CLift6502::R;
		auto K = CLift6502::K;
		const CLsCode::MX_VARNODE vA = R( MX_RO_A ), vX = R( MX_RO_X ), vY = R( MX_RO_Y ), vS = R( MX_RO_S );
		const uint16_t ui16Next = uint16_t( _diInstruction.ui64NextAddress );
		const uint64_t ui64Target = _diInstruction.ui8TargetCount ? (_diInstruction.ui64Targets[0] & 0xFFFF) : 0;
		lL.Address();
		auto fBranch = [&]( uint32_t _ui32Flag, bool _bSet ) {
			const CLsCode::MX_VARNODE vCond = _bSet ? R( _ui32Flag ) : lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, R( _ui32Flag ) );
			lbB.Op( CLsCode::MX_LO_CBRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( ui64Target, 2 ), vCond );
		};
		auto fLoad = [&]( const CLsCode::MX_VARNODE &_vReg ) {
			lbB.Copy( _vReg, lL.Read() );
			lL.Nz( _vReg );
		};
		auto fLogic = [&]( uint8_t _ui8Op, const CLsCode::MX_VARNODE &_vM ) {
			lbB.Op( _ui8Op, vA, vA, _vM );
			lL.Nz( vA );
		};
		auto fStep = [&]( const CLsCode::MX_VARNODE &_vReg, uint8_t _ui8Op ) {
			lbB.Op( _ui8Op, _vReg, _vReg, K( 1 ) );
			lL.Nz( _vReg );
		};
		auto fMemStep = [&]( uint8_t _ui8Op ) {
			const CLsCode::MX_VARNODE vRes = lbB.Binary( _ui8Op, 1, lL.Read(), K( 1 ) );
			lL.Write( vRes );
			return vRes;
		};
		auto fTransfer = [&]( const CLsCode::MX_VARNODE &_vDst, const CLsCode::MX_VARNODE &_vSrc, bool _bFlags ) {
			lbB.Copy( _vDst, _vSrc );
			if ( _bFlags ) { lL.Nz( _vDst ); }
		};
		auto fIndexReg = [&]() { return (lL.m_ui8Mode == CDisasm6502::MX_A_ABX || lL.m_ui8Mode == CDisasm6502::MX_A_ZPX || lL.m_ui8Mode == CDisasm6502::MX_A_IZX) ? vX : vY; };
		auto fBase = [&]() -> CLsCode::MX_VARNODE {
			if ( lL.m_ui8Mode == CDisasm6502::MX_A_IZY ) { return lL.Pointer(); }
			return CLift6502::K2( uint16_t( lL.m_ui8Lo | (lL.m_ui8Hi << 8) ) );
		};
		switch ( _diInstruction.ui32Mnemonic ) {
			case CDisasm6502::MX_M_ADC : { lL.Adc( lL.Read() ); break; }
			case CDisasm6502::MX_M_SBC : { lL.Sbc( lL.Read() ); break; }
			case CDisasm6502::MX_M_AND : { fLogic( CLsCode::MX_LO_INT_AND, lL.Read() ); break; }
			case CDisasm6502::MX_M_ORA : { fLogic( CLsCode::MX_LO_INT_OR, lL.Read() ); break; }
			case CDisasm6502::MX_M_EOR : { fLogic( CLsCode::MX_LO_INT_XOR, lL.Read() ); break; }
			case CDisasm6502::MX_M_ASL : {}
			case CDisasm6502::MX_M_LSR : {}
			case CDisasm6502::MX_M_ROL : {}
			case CDisasm6502::MX_M_ROR : {
				lL.Write( lL.Shift( _diInstruction.ui32Mnemonic, lL.Read() ) );
				break;
			}
			case CDisasm6502::MX_M_BCC : { fBranch( MX_RO_C, false ); break; }
			case CDisasm6502::MX_M_BCS : { fBranch( MX_RO_C, true ); break; }
			case CDisasm6502::MX_M_BEQ : { fBranch( MX_RO_Z, true ); break; }
			case CDisasm6502::MX_M_BNE : { fBranch( MX_RO_Z, false ); break; }
			case CDisasm6502::MX_M_BMI : { fBranch( MX_RO_N, true ); break; }
			case CDisasm6502::MX_M_BPL : { fBranch( MX_RO_N, false ); break; }
			case CDisasm6502::MX_M_BVC : { fBranch( MX_RO_V, false ); break; }
			case CDisasm6502::MX_M_BVS : { fBranch( MX_RO_V, true ); break; }
			case CDisasm6502::MX_M_BIT : {
				const CLsCode::MX_VARNODE vM = lL.Read();
				lbB.Op( CLsCode::MX_LO_INT_EQUAL, R( MX_RO_Z ), lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vA, vM ), K( 0 ) );
				lbB.Op( CLsCode::MX_LO_INT_SLESS, R( MX_RO_N ), vM, K( 0 ) );
				lbB.Copy( R( MX_RO_V ), lL.Bit( vM, 0x40 ) );
				break;
			}
			case CDisasm6502::MX_M_BRK : {
				const uint16_t ui16Ret = uint16_t( lL.m_ui16Address + 2 );
				lL.Push( K( ui16Ret >> 8 ) );
				lL.Push( K( ui16Ret & 0xFF ) );
				lL.Push( lL.Status( 0x30 ) );
				lbB.Copy( R( MX_RO_I ), K( 1 ) );
				lbB.Op( CLsCode::MX_LO_CALLIND, CLsCode::MX_VARNODE(), lL.Word( CLsCode::Ram( 0xFFFF, 1 ), CLsCode::Ram( 0xFFFE, 1 ) ) );
				break;
			}
			case CDisasm6502::MX_M_CLC : { lbB.Copy( R( MX_RO_C ), K( 0 ) ); break; }
			case CDisasm6502::MX_M_SEC : { lbB.Copy( R( MX_RO_C ), K( 1 ) ); break; }
			case CDisasm6502::MX_M_CLD : { lbB.Copy( R( MX_RO_D ), K( 0 ) ); break; }
			case CDisasm6502::MX_M_SED : { lbB.Copy( R( MX_RO_D ), K( 1 ) ); break; }
			case CDisasm6502::MX_M_CLI : { lbB.Copy( R( MX_RO_I ), K( 0 ) ); break; }
			case CDisasm6502::MX_M_SEI : { lbB.Copy( R( MX_RO_I ), K( 1 ) ); break; }
			case CDisasm6502::MX_M_CLV : { lbB.Copy( R( MX_RO_V ), K( 0 ) ); break; }
			case CDisasm6502::MX_M_CMP : { lL.Compare( vA, lL.Read() ); break; }
			case CDisasm6502::MX_M_CPX : { lL.Compare( vX, lL.Read() ); break; }
			case CDisasm6502::MX_M_CPY : { lL.Compare( vY, lL.Read() ); break; }
			case CDisasm6502::MX_M_DEC : { lL.Nz( fMemStep( CLsCode::MX_LO_INT_SUB ) ); break; }
			case CDisasm6502::MX_M_INC : { lL.Nz( fMemStep( CLsCode::MX_LO_INT_ADD ) ); break; }
			case CDisasm6502::MX_M_DEX : { fStep( vX, CLsCode::MX_LO_INT_SUB ); break; }
			case CDisasm6502::MX_M_DEY : { fStep( vY, CLsCode::MX_LO_INT_SUB ); break; }
			case CDisasm6502::MX_M_INX : { fStep( vX, CLsCode::MX_LO_INT_ADD ); break; }
			case CDisasm6502::MX_M_INY : { fStep( vY, CLsCode::MX_LO_INT_ADD ); break; }
			case CDisasm6502::MX_M_JMP : {
				if ( lL.m_ui8Mode == CDisasm6502::MX_A_IND ) {
					const uint16_t ui16Ptr = uint16_t( lL.m_ui8Lo | (lL.m_ui8Hi << 8) );
					const uint16_t ui16Ptr1 = uint16_t( (ui16Ptr & 0xFF00) | ((ui16Ptr + 1) & 0x00FF) );
					lbB.Op( CLsCode::MX_LO_BRANCHIND, CLsCode::MX_VARNODE(), lL.Word( CLsCode::Ram( ui16Ptr1, 1 ), CLsCode::Ram( ui16Ptr, 1 ) ) );
				}
				else { lbB.Op( CLsCode::MX_LO_BRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lL.m_vEa.ui64Offset, 2 ) ); }
				break;
			}
			case CDisasm6502::MX_M_JSR : {
				const uint16_t ui16Ret = uint16_t( lL.m_ui16Address + 2 );
				lL.Push( K( ui16Ret >> 8 ) );
				lL.Push( K( ui16Ret & 0xFF ) );
				if ( (ui16Ret & 0xFF00) == 0x0100 ) {
					lbB.Op( CLsCode::MX_LO_CALLIND, CLsCode::MX_VARNODE(), lL.Word( CLsCode::Ram( ui16Ret, 1 ), K( lL.m_ui8Lo ) ) );
				}
				else { lbB.Op( CLsCode::MX_LO_CALL, CLsCode::MX_VARNODE(), CLsCode::Ram( lL.m_vEa.ui64Offset, 2 ) ); }
				break;
			}
			case CDisasm6502::MX_M_LDA : { fLoad( vA ); break; }
			case CDisasm6502::MX_M_LDX : { fLoad( vX ); break; }
			case CDisasm6502::MX_M_LDY : { fLoad( vY ); break; }
			case CDisasm6502::MX_M_STA : { lL.Write( vA ); break; }
			case CDisasm6502::MX_M_STX : { lL.Write( vX ); break; }
			case CDisasm6502::MX_M_STY : { lL.Write( vY ); break; }
			case CDisasm6502::MX_M_NOP : { break; }
			case CDisasm6502::MX_M_PHA : { lL.Push( vA ); break; }
			case CDisasm6502::MX_M_PHP : { lL.Push( lL.Status( 0x30 ) ); break; }
			case CDisasm6502::MX_M_PLA : {
				lbB.Copy( vA, lL.Pull() );
				lL.Nz( vA );
				break;
			}
			case CDisasm6502::MX_M_PLP : { lL.SetStatus( lL.Pull() ); break; }
			case CDisasm6502::MX_M_RTI : {
				lL.SetStatus( lL.Pull() );
				const CLsCode::MX_VARNODE vLo = lL.Pull();
				const CLsCode::MX_VARNODE vHi = lL.Pull();
				lbB.Op( CLsCode::MX_LO_RETURN, CLsCode::MX_VARNODE(), lL.Word( vHi, vLo ) );
				break;
			}
			case CDisasm6502::MX_M_RTS : {
				const CLsCode::MX_VARNODE vLo = lL.Pull();
				const CLsCode::MX_VARNODE vHi = lL.Pull();
				lbB.Op( CLsCode::MX_LO_RETURN, CLsCode::MX_VARNODE(), lbB.Binary( CLsCode::MX_LO_INT_ADD, 2, lL.Word( vHi, vLo ), CLift6502::K2( 1 ) ) );
				break;
			}
			case CDisasm6502::MX_M_TAX : { fTransfer( vX, vA, true ); break; }
			case CDisasm6502::MX_M_TAY : { fTransfer( vY, vA, true ); break; }
			case CDisasm6502::MX_M_TXA : { fTransfer( vA, vX, true ); break; }
			case CDisasm6502::MX_M_TYA : { fTransfer( vA, vY, true ); break; }
			case CDisasm6502::MX_M_TSX : { fTransfer( vX, vS, true ); break; }
			case CDisasm6502::MX_M_TXS : { fTransfer( vS, vX, false ); break; }
			case CDisasm6502::MX_M_SLO : {}
			case CDisasm6502::MX_M_RLA : {}
			case CDisasm6502::MX_M_SRE : {}
			case CDisasm6502::MX_M_RRA : {
				const uint32_t ui32Shift = _diInstruction.ui32Mnemonic == CDisasm6502::MX_M_SLO ? uint32_t( CDisasm6502::MX_M_ASL ) :
					_diInstruction.ui32Mnemonic == CDisasm6502::MX_M_RLA ? uint32_t( CDisasm6502::MX_M_ROL ) :
					_diInstruction.ui32Mnemonic == CDisasm6502::MX_M_SRE ? uint32_t( CDisasm6502::MX_M_LSR ) : uint32_t( CDisasm6502::MX_M_ROR );
				const CLsCode::MX_VARNODE vRes = lL.Keep( lL.Shift( ui32Shift, lL.Read() ) );
				lL.Write( vRes );
				switch ( _diInstruction.ui32Mnemonic ) {
					case CDisasm6502::MX_M_SLO : { fLogic( CLsCode::MX_LO_INT_OR, vRes ); break; }
					case CDisasm6502::MX_M_RLA : { fLogic( CLsCode::MX_LO_INT_AND, vRes ); break; }
					case CDisasm6502::MX_M_SRE : { fLogic( CLsCode::MX_LO_INT_XOR, vRes ); break; }
					default : { lL.Adc( vRes ); }
				}
				break;
			}
			case CDisasm6502::MX_M_SAX : { lL.Write( lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vA, vX ) ); break; }
			case CDisasm6502::MX_M_LAX : {
				CLsCode::MX_VARNODE vM = lL.Read();
				if ( lL.m_ui8Mode == CDisasm6502::MX_A_IMM ) { vM = lbB.Binary( CLsCode::MX_LO_INT_AND, 1, lbB.Binary( CLsCode::MX_LO_INT_OR, 1, vA, K( MX_U_MAGIC ) ), vM ); }
				lbB.Copy( vA, vM );
				lbB.Copy( vX, vA );
				lL.Nz( vA );
				break;
			}
			case CDisasm6502::MX_M_DCP : {
				const CLsCode::MX_VARNODE vRes = lL.Keep( fMemStep( CLsCode::MX_LO_INT_SUB ) );
				lL.Compare( vA, vRes );
				break;
			}
			case CDisasm6502::MX_M_ISC : {
				const CLsCode::MX_VARNODE vRes = lL.Keep( fMemStep( CLsCode::MX_LO_INT_ADD ) );
				lL.Sbc( vRes );
				break;
			}
			case CDisasm6502::MX_M_ANC : {
				fLogic( CLsCode::MX_LO_INT_AND, lL.Read() );
				lbB.Copy( R( MX_RO_C ), R( MX_RO_N ) );
				break;
			}
			case CDisasm6502::MX_M_ALR : {
				lbB.Op( CLsCode::MX_LO_INT_AND, vA, vA, lL.Read() );
				lbB.Copy( vA, lL.Shift( CDisasm6502::MX_M_LSR, vA ) );
				break;
			}
			case CDisasm6502::MX_M_ARR : {
				const CLsCode::MX_VARNODE vT = lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vA, lL.Read() );
				const CLsCode::MX_VARNODE vRes = lbB.Binary( CLsCode::MX_LO_INT_OR, 1, lbB.Binary( CLsCode::MX_LO_INT_RIGHT, 1, vT, K( 1 ) ), lbB.Binary( CLsCode::MX_LO_INT_LEFT, 1, R( MX_RO_C ), K( 7 ) ) );
				const size_t sDec = lbB.Label(), sEnd = lbB.Label();
				if ( m_bDecimal ) { lbB.GotoIf( sDec, R( MX_RO_D ) ); }
				lbB.Copy( vA, vRes );
				lL.Nz( vA );
				lbB.Copy( R( MX_RO_C ), lL.Bit( vA, 0x40 ) );
				lbB.Op( CLsCode::MX_LO_INT_XOR, R( MX_RO_V ), R( MX_RO_C ), lL.Bit( vA, 0x20 ) );
				if ( m_bDecimal ) {
					lbB.Goto( sEnd );
					lbB.Bind( sDec );
					lbB.Copy( R( MX_RO_N ), R( MX_RO_C ) );
					lbB.Op( CLsCode::MX_LO_INT_EQUAL, R( MX_RO_Z ), vRes, K( 0 ) );
					lbB.Copy( R( MX_RO_V ), lL.Bit( lbB.Binary( CLsCode::MX_LO_INT_XOR, 1, vT, vRes ), 0x40 ) );
					const CLsCode::MX_VARNODE vT2 = lL.Z2( vT );
					const CLsCode::MX_VARNODE vLoFix = lbB.Binary( CLsCode::MX_LO_INT_LESS, 1, CLift6502::K2( 5 ), lbB.Binary( CLsCode::MX_LO_INT_ADD, 2,
						lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vT2, CLift6502::K2( 0x0F ) ), lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vT2, CLift6502::K2( 0x01 ) ) ) );
					const CLsCode::MX_VARNODE vLoAdj = lbB.Binary( CLsCode::MX_LO_INT_OR, 1, lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vRes, K( 0xF0 ) ),
						lbB.Binary( CLsCode::MX_LO_INT_AND, 1, lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, vRes, K( 6 ) ), K( 0x0F ) ) );
					const CLsCode::MX_VARNODE vR1 = lL.Select( vLoFix, vLoAdj, vRes );
					const CLsCode::MX_VARNODE vHiFix = lbB.Binary( CLsCode::MX_LO_INT_LESS, 1, CLift6502::K2( 0x50 ), lbB.Binary( CLsCode::MX_LO_INT_ADD, 2,
						lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vT2, CLift6502::K2( 0xF0 ) ), lbB.Binary( CLsCode::MX_LO_INT_AND, 2, vT2, CLift6502::K2( 0x10 ) ) ) );
					lbB.Copy( vA, lL.Select( vHiFix, lbB.Binary( CLsCode::MX_LO_INT_ADD, 1, vR1, K( 0x60 ) ), vR1 ) );
					lbB.Copy( R( MX_RO_C ), vHiFix );
					lbB.Bind( sEnd );
				}
				break;
			}
			case CDisasm6502::MX_M_AXS : {
				const CLsCode::MX_VARNODE vAx = lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vA, vX );
				const CLsCode::MX_VARNODE vM = lL.Read();
				lbB.Op( CLsCode::MX_LO_INT_LESSEQUAL, R( MX_RO_C ), vM, vAx );
				lbB.Op( CLsCode::MX_LO_INT_SUB, vX, vAx, vM );
				lL.Nz( vX );
				break;
			}
			case CDisasm6502::MX_M_LAS : {
				const CLsCode::MX_VARNODE vV = lbB.Binary( CLsCode::MX_LO_INT_AND, 1, lL.Read(), vS );
				lbB.Copy( vA, vV );
				lbB.Copy( vX, vV );
				lbB.Copy( vS, vV );
				lL.Nz( vV );
				break;
			}
			case CDisasm6502::MX_M_XAA : {
				lbB.Op( CLsCode::MX_LO_INT_AND, vA, lbB.Binary( CLsCode::MX_LO_INT_AND, 1, lbB.Binary( CLsCode::MX_LO_INT_OR, 1, vA, K( MX_U_MAGIC ) ), vX ), lL.Read() );
				lL.Nz( vA );
				break;
			}
			case CDisasm6502::MX_M_SHA : { lL.StoreHigh( lbB.Binary( CLsCode::MX_LO_INT_AND, 1, vA, vX ), fBase(), fIndexReg() ); break; }
			case CDisasm6502::MX_M_SHX : { lL.StoreHigh( vX, fBase(), fIndexReg() ); break; }
			case CDisasm6502::MX_M_SHY : { lL.StoreHigh( vY, fBase(), fIndexReg() ); break; }
			case CDisasm6502::MX_M_TAS : {
				lbB.Op( CLsCode::MX_LO_INT_AND, vS, vA, vX );
				lL.StoreHigh( vS, fBase(), fIndexReg() );
				break;
			}
			case CDisasm6502::MX_M_JAM : {
				lbB.Intrinsic( CLsCode::MX_LI_HALT, CLsCode::MX_VARNODE(), std::vector<CLsCode::MX_VARNODE>() );
				lbB.Op( CLsCode::MX_LO_BRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lL.m_ui16Address, 2 ) );
				break;
			}
			default : {
				lbB.Intrinsic( CLsCode::MX_LI_UNSUPPORTED, CLsCode::MX_VARNODE(), std::vector<CLsCode::MX_VARNODE>() );
				lbB.Inexact();
			}
		}
		(void)ui16Next;
		lbB.Finish();
		return true;
	}

}	// namespace mx
