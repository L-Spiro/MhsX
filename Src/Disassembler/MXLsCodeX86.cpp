#include "MXLsCodeX86.h"
#include "MXDisasmX86.h"
#include "MXDisasmX86Formatter.h"

#include <algorithm>


namespace mx {

	namespace {

		/**
		 * Class CLiftX86
		 * \brief The state of the translation of one x86 instruction: operands, sizes, flags, and the stack.
		 **/
		class CLiftX86 {
		public :
			CLiftX86( CLsBuilder &_lbB, const MX_DIS_INSTRUCTION &_diI, const CLsLifterX86 &_llL ) :
				m_lbB( _lbB ),
				m_diI( _diI ),
				m_llL( _llL ) {
				uint32_t ui32Bits = _diI.ui32Architecture == MX_DA_X86_16 ? 16 : (_diI.ui32Architecture == MX_DA_X86_32 ? 32 : 64);
				if ( _diI.ui32Mode & MX_DM_LONG ) { ui32Bits = 64; }
				else if ( _diI.ui32Mode & (MX_DM_OPERAND_16 | MX_DM_REAL | MX_DM_VIRTUAL_8086) ) { ui32Bits = 16; }
				else if ( _diI.ui32Mode & MX_DM_OPERAND_32 ) { ui32Bits = 32; }
				m_b64 = ui32Bits == 64;
				m_bReal = (_diI.ui32Mode & (MX_DM_REAL | MX_DM_VIRTUAL_8086)) != 0 || (_diI.ui32Architecture == MX_DA_X86_16 && !(_diI.ui32Mode & MX_DM_PROTECTED));
				uint32_t ui32Asz = ui32Bits / 8;
				m_ui32Ssz = ui32Asz;
				if ( _diI.HasPrefix( MX_DPK_ADDRESS_SIZE ) ) { ui32Asz = (ui32Asz == 8) ? 4 : (ui32Asz == 4 ? 2 : 4); }
				m_ui32Asz = ui32Asz;
			}


			// == Members.
			/** The builder. */
			CLsBuilder &													m_lbB;
			/** The instruction. */
			const MX_DIS_INSTRUCTION &										m_diI;
			/** The lifter. */
			const CLsLifterX86 &											m_llL;
			/** True in 64-bit code. */
			bool															m_b64 = false;
			/** True in real or virtual-8086 mode. */
			bool															m_bReal = false;
			/** The address size, in bytes. */
			uint32_t														m_ui32Asz = 8;
			/** The stack address size, in bytes. */
			uint32_t														m_ui32Ssz = 8;
			/** Flags written by the translation so far (CLsLifterX86::MX_FLAGS bits). */
			uint32_t														m_ui32Done = 0;
			/** The addresses of the memory operands, computed once (an operand's address does not change when the instruction writes a register it uses). */
			CLsCode::MX_VARNODE												m_vEa[MX_DL_MAX_OPERANDS];


			// == Functions.
			/**
			 * Makes a constant.
			 *
			 * \param _ui64V The value.
			 * \param _ui32S The size.
			 * \return Returns the varnode.
			 **/
			static CLsCode::MX_VARNODE										K( uint64_t _ui64V, uint32_t _ui32S ) { return CLsCode::Const( _ui64V, _ui32S ); }

			/**
			 * Appends a binary operation.
			 *
			 * \param _ui8Op The operation.
			 * \param _vA The first input.
			 * \param _vB The second input.
			 * \return Returns the output (the size of the first input).
			 **/
			CLsCode::MX_VARNODE												Bin( uint8_t _ui8Op, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB ) { return m_lbB.Binary( _ui8Op, _vA.ui32Size, _vA, _vB ); }

			/**
			 * Appends a comparison or other operation with a 1-byte result.
			 *
			 * \param _ui8Op The operation.
			 * \param _vA The first input.
			 * \param _vB The second input.
			 * \return Returns the 1-byte output.
			 **/
			CLsCode::MX_VARNODE												Test( uint8_t _ui8Op, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB ) { return m_lbB.Binary( _ui8Op, 1, _vA, _vB ); }

			/**
			 * Converts a value to a size (zero-extending or truncating).
			 *
			 * \param _vV The value.
			 * \param _ui32S The size.
			 * \return Returns the value at the size.
			 **/
			CLsCode::MX_VARNODE												Fit( const CLsCode::MX_VARNODE &_vV, uint32_t _ui32S ) {
				if ( _vV.ui32Size == _ui32S ) { return _vV; }
				if ( _vV.IsConstant() ) { return K( _vV.ui64Offset, _ui32S ); }
				if ( _vV.ui32Size < _ui32S ) { return m_lbB.Unary( CLsCode::MX_LO_INT_ZEXT, _ui32S, _vV ); }
				return m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, _ui32S, _vV, K( 0, 1 ) );
			}

			/**
			 * Sign-extends a value to a size.
			 *
			 * \param _vV The value.
			 * \param _ui32S The size.
			 * \return Returns the value at the size.
			 **/
			CLsCode::MX_VARNODE												Sext( const CLsCode::MX_VARNODE &_vV, uint32_t _ui32S ) {
				if ( _vV.ui32Size >= _ui32S ) { return Fit( _vV, _ui32S ); }
				return m_lbB.Unary( CLsCode::MX_LO_INT_SEXT, _ui32S, _vV );
			}

			/**
			 * Gets the high part of a value.
			 *
			 * \param _vV The value.
			 * \param _ui32Byte The first byte of the part.
			 * \param _ui32S The size of the part.
			 * \return Returns the part.
			 **/
			CLsCode::MX_VARNODE												Part( const CLsCode::MX_VARNODE &_vV, uint32_t _ui32Byte, uint32_t _ui32S ) { return m_lbB.Binary( CLsCode::MX_LO_SUBPIECE, _ui32S, _vV, K( _ui32Byte, 1 ) ); }

			/**
			 * Copies a value into a temporary if it lives in a register or memory (so that it survives later writes).
			 *
			 * \param _vV The value.
			 * \return Returns the value or its copy.
			 **/
			CLsCode::MX_VARNODE												Keep( const CLsCode::MX_VARNODE &_vV ) {
				if ( _vV.IsConstant() || _vV.ui8Space == CLsCode::MX_LS_TEMP ) { return _vV; }
				return m_lbB.Unary( CLsCode::MX_LO_COPY, _vV.ui32Size, _vV );
			}

			/**
			 * Chooses between two values without branching.
			 *
			 * \param _vCond The condition (0 or 1).
			 * \param _vYes The value if the condition is 1.
			 * \param _vNo The value if the condition is 0.
			 * \return Returns the chosen value.
			 **/
			CLsCode::MX_VARNODE												Select( const CLsCode::MX_VARNODE &_vCond, const CLsCode::MX_VARNODE &_vYes, const CLsCode::MX_VARNODE &_vNo ) {
				const uint32_t ui32S = _vYes.ui32Size;
				const CLsCode::MX_VARNODE vC = Fit( _vCond, ui32S );
				return Bin( CLsCode::MX_LO_INT_ADD, _vNo, Bin( CLsCode::MX_LO_INT_MULT, vC, Bin( CLsCode::MX_LO_INT_SUB, _vYes, _vNo ) ) );
			}

			/**
			 * Gets a general register by number.
			 *
			 * \param _ui32Index The number (0 for RAX).
			 * \param _ui32S The size (1 for the low byte).
			 * \return Returns the varnode.
			 **/
			CLsCode::MX_VARNODE												Gpr( uint32_t _ui32Index, uint32_t _ui32S ) const {
				return CLsCode::Reg( m_llL.Offset( CDisasmX86::MX_R_RAX + _ui32Index ), _ui32S );
			}

			/**
			 * Gets a flag.
			 *
			 * \param _ui32F The CLsLifterX86::MX_FLAGS value.
			 * \return Returns the varnode.
			 **/
			CLsCode::MX_VARNODE												F( uint32_t _ui32F ) const { return m_llL.Flag( _ui32F ); }

			/**
			 * Sets a flag.
			 *
			 * \param _ui32F The CLsLifterX86::MX_FLAGS value.
			 * \param _vV The value (0 or 1).
			 **/
			void															SetF( uint32_t _ui32F, const CLsCode::MX_VARNODE &_vV ) {
				m_lbB.Copy( F( _ui32F ), Fit( _vV, 1 ) );
				m_ui32Done |= 1U << _ui32F;
			}

			/**
			 * Gets the decoder flag bit (MX_DIS_STATUS_FLAGS) of a flag.
			 *
			 * \param _ui32F The CLsLifterX86::MX_FLAGS value.
			 * \return Returns the bit, or 0.
			 **/
			static uint64_t													DecoderFlag( uint32_t _ui32F ) {
				switch ( _ui32F ) {
					case CLsLifterX86::MX_F_CF : { return MX_DSF_CARRY; }
					case CLsLifterX86::MX_F_PF : { return MX_DSF_PARITY; }
					case CLsLifterX86::MX_F_AF : { return MX_DSF_HALF_CARRY; }
					case CLsLifterX86::MX_F_ZF : { return MX_DSF_ZERO; }
					case CLsLifterX86::MX_F_SF : { return MX_DSF_NEGATIVE; }
					case CLsLifterX86::MX_F_TF : { return MX_DSF_TRAP; }
					case CLsLifterX86::MX_F_IF : { return MX_DSF_INTERRUPT; }
					case CLsLifterX86::MX_F_DF : { return MX_DSF_DIRECTION; }
					case CLsLifterX86::MX_F_OF : { return MX_DSF_OVERFLOW; }
					default : { return 0; }
				}
			}

			/**
			 * Marks every flag the instruction writes but the translation has not set as undefined.
			 **/
			void															Undefined() {
				const uint64_t ui64All = m_diI.ui64FlagsWritten | m_diI.ui64FlagsUndefined;
				for ( uint32_t I = 0; I < CLsLifterX86::MX_F_TOTAL; ++I ) {
					const uint64_t ui64Bit = DecoderFlag( I );
					if ( !ui64Bit || !(ui64All & ui64Bit) || (m_ui32Done & (1U << I)) ) { continue; }
					m_lbB.Intrinsic( CLsCode::MX_LI_UNDEFINED, F( I ), std::vector<CLsCode::MX_VARNODE>() );
					m_ui32Done |= 1U << I;
				}
			}

			/**
			 * Sets ZF, SF, and PF from a result.
			 *
			 * \param _vRes The result.
			 **/
			void															Szp( const CLsCode::MX_VARNODE &_vRes ) {
				SetF( CLsLifterX86::MX_F_ZF, Test( CLsCode::MX_LO_INT_EQUAL, _vRes, K( 0, _vRes.ui32Size ) ) );
				SetF( CLsLifterX86::MX_F_SF, Test( CLsCode::MX_LO_INT_SLESS, _vRes, K( 0, _vRes.ui32Size ) ) );
				const CLsCode::MX_VARNODE vCount = m_lbB.Unary( CLsCode::MX_LO_POPCOUNT, 1, Fit( _vRes, 1 ) );
				SetF( CLsLifterX86::MX_F_PF, Test( CLsCode::MX_LO_INT_EQUAL, Bin( CLsCode::MX_LO_INT_AND, vCount, K( 1, 1 ) ), K( 0, 1 ) ) );
			}

			/**
			 * Sets AF from the inputs and result of an addition or subtraction.
			 *
			 * \param _vA The first input.
			 * \param _vB The second input.
			 * \param _vRes The result.
			 **/
			void															Af( const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB, const CLsCode::MX_VARNODE &_vRes ) {
				const CLsCode::MX_VARNODE vX = Bin( CLsCode::MX_LO_INT_XOR, Bin( CLsCode::MX_LO_INT_XOR, Fit( _vA, 1 ), Fit( _vB, 1 ) ), Fit( _vRes, 1 ) );
				SetF( CLsLifterX86::MX_F_AF, Test( CLsCode::MX_LO_INT_NOTEQUAL, Bin( CLsCode::MX_LO_INT_AND, vX, K( 0x10, 1 ) ), K( 0, 1 ) ) );
			}

			/**
			 * Sets the sign bit of a value as a flag.
			 *
			 * \param _ui32F The flag.
			 * \param _vV The value.
			 **/
			void															SignF( uint32_t _ui32F, const CLsCode::MX_VARNODE &_vV ) {
				SetF( _ui32F, Test( CLsCode::MX_LO_INT_SLESS, _vV, K( 0, _vV.ui32Size ) ) );
			}

			/**
			 * Gets a bit of a value.
			 *
			 * \param _vV The value.
			 * \param _vBit The bit number (the size of the value).
			 * \return Returns the bit (1 byte, 0 or 1).
			 **/
			CLsCode::MX_VARNODE												BitOf( const CLsCode::MX_VARNODE &_vV, const CLsCode::MX_VARNODE &_vBit ) {
				return Fit( Bin( CLsCode::MX_LO_INT_AND, Bin( CLsCode::MX_LO_INT_RIGHT, _vV, Fit( _vBit, _vV.ui32Size ) ), K( 1, _vV.ui32Size ) ), 1 );
			}

			/**
			 * Gets the register varnode of an operand.
			 *
			 * \param _drReg The register.
			 * \return Returns the varnode.
			 **/
			CLsCode::MX_VARNODE												Reg( const MX_DIS_REGISTER &_drReg ) const { return m_llL.Var( _drReg ); }

			/**
			 * Computes the address of a memory operand, including FS and GS bases (and segment bases in real mode).
			 *
			 * \param _doOp The operand.
			 * \param _bSegment False to leave out the segment base (LEA).
			 * \return Returns the 8-byte address.
			 **/
			CLsCode::MX_VARNODE												Ea( const MX_DIS_OPERAND &_doOp, bool _bSegment = true ) {
				const MX_DIS_MEMORY & dmMem = _doOp.mMemory;
				const uint32_t ui32Asz = dmMem.ui16AddressBits ? std::max<uint32_t>( dmMem.ui16AddressBits / 8, 2 ) : m_ui32Asz;
				CLsCode::MX_VARNODE vAddr;
				const bool bBase = dmMem.rBase.Valid() && !(dmMem.ui32Flags & MX_DMF_PC_RELATIVE), bIndex = dmMem.rIndex.Valid();
				if ( dmMem.ui32Flags & MX_DMF_PC_RELATIVE ) {
					const uint64_t ui64A = (dmMem.ui32Flags & MX_DMF_ADDRESS_KNOWN) ? dmMem.ui64Address : uint64_t( int64_t( m_diI.ui64NextAddress ) + dmMem.i64Displacement );
					vAddr = K( ui64A, ui32Asz );
				}
				else {
					vAddr = K( uint64_t( dmMem.i64Displacement ), ui32Asz );
					if ( bBase ) {
						const CLsCode::MX_VARNODE vBase = Fit( Reg( dmMem.rBase ), ui32Asz );
						vAddr = dmMem.i64Displacement ? Bin( CLsCode::MX_LO_INT_ADD, vBase, vAddr ) : vBase;
					}
					if ( bIndex && dmMem.rIndex.ui8Class != MX_DRC_VECTOR ) {
						CLsCode::MX_VARNODE vIdx = Fit( Reg( dmMem.rIndex ), ui32Asz );
						if ( dmMem.ui8Scale > 1 ) { vIdx = Bin( CLsCode::MX_LO_INT_MULT, vIdx, K( dmMem.ui8Scale, ui32Asz ) ); }
						vAddr = (bBase || dmMem.i64Displacement) ? Bin( CLsCode::MX_LO_INT_ADD, vAddr, vIdx ) : vIdx;
					}
				}
				vAddr = Fit( vAddr, 8 );
				if ( !_bSegment || !dmMem.rSegment.Valid() ) { return vAddr; }
				if ( dmMem.rSegment.ui32Id == CDisasmX86::MX_R_FS || dmMem.rSegment.ui32Id == CDisasmX86::MX_R_GS ) {
					return Bin( CLsCode::MX_LO_INT_ADD, vAddr, m_llL.SegmentBase( dmMem.rSegment.ui32Id == CDisasmX86::MX_R_GS ) );
				}
				if ( m_bReal ) {
					const CLsCode::MX_VARNODE vSeg = Bin( CLsCode::MX_LO_INT_LEFT, Fit( Reg( dmMem.rSegment ), 8 ), K( 4, 8 ) );
					return Bin( CLsCode::MX_LO_INT_ADD, vAddr, vSeg );
				}
				return vAddr;
			}

			/**
			 * Gets the size of an operand.
			 *
			 * \param _sOp The index of the operand.
			 * \return Returns the size, in bytes.
			 **/
			uint32_t														Size( size_t _sOp ) const {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[_sOp];
				if ( doOp.ui32SizeBits ) { return std::max<uint32_t>( doOp.ui32SizeBits / 8, 1 ); }
				if ( doOp.ui8Kind == MX_DOK_REGISTER ) { return std::max<uint32_t>( doOp.rRegister.ui16SizeBits / 8, 1 ); }
				return 1;
			}

			/**
			 * Reads an operand.
			 *
			 * \param _sOp The index of the operand.
			 * \param _ui32S The size to read (0 for the operand's size).
			 * \return Returns the value.
			 **/
			CLsCode::MX_VARNODE												Read( size_t _sOp, uint32_t _ui32S = 0 ) {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[_sOp];
				const uint32_t ui32S = _ui32S ? _ui32S : Size( _sOp );
				switch ( doOp.ui8Kind ) {
					case MX_DOK_REGISTER : {
						const CLsCode::MX_VARNODE vReg = Reg( doOp.rRegister );
						return ui32S == vReg.ui32Size ? vReg : (ui32S < vReg.ui32Size ? CLsCode::Reg( vReg.ui64Offset, ui32S ) : Fit( vReg, ui32S ));
					}
					case MX_DOK_IMMEDIATE : {}
					case MX_DOK_PORT : {}
					case MX_DOK_BIT_NUMBER : { return K( doOp.ui64Value, ui32S ); }
					case MX_DOK_ADDRESS : { return K( doOp.ui64Value, 8 ); }
					case MX_DOK_MEMORY : {
						if ( doOp.ui32Flags & MX_DOF_ADDRESS_ONLY ) { return OpEa( _sOp ); }
						return m_lbB.Load( ui32S, OpEa( _sOp ) );
					}
					default : { return K( 0, ui32S ); }
				}
			}

			/**
			 * Writes a register, zero-extending 32-bit general registers into their 64-bit parents in 64-bit code.
			 *
			 * \param _vReg The register varnode.
			 * \param _vV The value.
			 **/
			void															WriteVar( const CLsCode::MX_VARNODE &_vReg, const CLsCode::MX_VARNODE &_vV ) {
				if ( !_vReg.Valid() ) { return; }
				const CLsCode::MX_VARNODE vV = Fit( _vV, _vReg.ui32Size );
				const uint64_t ui64Gpr0 = m_llL.Offset( CDisasmX86::MX_R_RAX );
				if ( m_b64 && _vReg.ui32Size == 4 && _vReg.ui64Offset >= ui64Gpr0 && _vReg.ui64Offset < ui64Gpr0 + 16 * 8 && ((_vReg.ui64Offset - ui64Gpr0) % 8) == 0 ) {
					m_lbB.Copy( CLsCode::Reg( _vReg.ui64Offset, 8 ), Fit( vV, 8 ) );
					return;
				}
				m_lbB.Copy( _vReg, vV );
			}

			/**
			 * Writes an operand.
			 *
			 * \param _sOp The index of the operand.
			 * \param _vV The value.
			 **/
			void															Write( size_t _sOp, const CLsCode::MX_VARNODE &_vV ) {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[_sOp];
				if ( doOp.ui8Kind == MX_DOK_REGISTER ) {
					const CLsCode::MX_VARNODE vReg = Reg( doOp.rRegister );
					const uint32_t ui32S = Size( _sOp );
					WriteVar( ui32S < vReg.ui32Size && doOp.rRegister.ui8Class != MX_DRC_GENERAL && doOp.rRegister.ui8Class != MX_DRC_STACK_POINTER ? CLsCode::Reg( vReg.ui64Offset, ui32S ) : vReg, _vV );
				}
				else if ( doOp.ui8Kind == MX_DOK_MEMORY ) { m_lbB.Store( OpEa( _sOp ), Fit( _vV, Size( _sOp ) ) ); }
			}

			/**
			 * Gets the address of a memory operand, computing it the first time it is needed.
			 *
			 * \param _sOp The index of the operand.
			 * \return Returns the 8-byte address.
			 **/
			CLsCode::MX_VARNODE												OpEa( size_t _sOp ) {
				if ( _sOp >= MX_DL_MAX_OPERANDS ) { return Ea( m_diI.oOperands[0] ); }
				if ( !m_vEa[_sOp].Valid() ) { m_vEa[_sOp] = Keep( Ea( m_diI.oOperands[_sOp] ) ); }
				return m_vEa[_sOp];
			}

			/**
			 * Determines whether the operand size is 16 bits because of a 66 prefix that REX.W does not override.
			 *
			 * \return Returns true for 16-bit operands.
			 **/
			bool															Osz16() const {
				if ( !m_diI.HasPrefix( MX_DPK_OPERAND_SIZE ) ) { return false; }
				for ( size_t I = 0; I < m_diI.ui8PrefixCount && I < MX_DL_MAX_PREFIXES; ++I ) {
					if ( m_diI.pPrefixes[I].ui8Kind == MX_DPK_REX && (m_diI.pPrefixes[I].ui32Value & 0x08) ) { return false; }
				}
				return true;
			}

			/**
			 * Gets the stack pointer.
			 *
			 * \return Returns RSP, ESP, or SP.
			 **/
			CLsCode::MX_VARNODE												Sp() const { return Gpr( 4, m_ui32Ssz ); }

			/**
			 * Pushes a value.
			 *
			 * \param _vV The value (its size is pushed).
			 **/
			void															Push( const CLsCode::MX_VARNODE &_vV ) {
				const CLsCode::MX_VARNODE vV = Keep( _vV );
				const CLsCode::MX_VARNODE vNew = Bin( CLsCode::MX_LO_INT_SUB, Sp(), K( vV.ui32Size, m_ui32Ssz ) );
				m_lbB.Store( Fit( vNew, 8 ), vV );
				WriteVar( Sp(), vNew );
			}

			/**
			 * Pops a value.
			 *
			 * \param _ui32S The size.
			 * \return Returns the value.
			 **/
			CLsCode::MX_VARNODE												Pop( uint32_t _ui32S ) {
				const CLsCode::MX_VARNODE vV = m_lbB.Load( _ui32S, Fit( Sp(), 8 ) );
				WriteVar( Sp(), Bin( CLsCode::MX_LO_INT_ADD, Sp(), K( _ui32S, m_ui32Ssz ) ) );
				return vV;
			}

			/**
			 * Evaluates a condition of the decoder from the flags.
			 *
			 * \param _ui8Cond The MX_DIS_CONDITION.
			 * \return Returns the condition (1 byte), or an invalid varnode.
			 **/
			CLsCode::MX_VARNODE												Cond( uint8_t _ui8Cond ) {
				using L = CLsLifterX86;
				auto fNot = [&]( const CLsCode::MX_VARNODE &_vV ) { return m_lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, _vV ); };
				switch ( _ui8Cond ) {
					case MX_DC_EQ : { return F( L::MX_F_ZF ); }
					case MX_DC_NE : { return fNot( F( L::MX_F_ZF ) ); }
					case MX_DC_CS : {}
					case MX_DC_LO : { return F( L::MX_F_CF ); }
					case MX_DC_CC : {}
					case MX_DC_HS : { return fNot( F( L::MX_F_CF ) ); }
					case MX_DC_LS : { return Test( CLsCode::MX_LO_BOOL_OR, F( L::MX_F_CF ), F( L::MX_F_ZF ) ); }
					case MX_DC_HI : { return fNot( Test( CLsCode::MX_LO_BOOL_OR, F( L::MX_F_CF ), F( L::MX_F_ZF ) ) ); }
					case MX_DC_MI : { return F( L::MX_F_SF ); }
					case MX_DC_PL : { return fNot( F( L::MX_F_SF ) ); }
					case MX_DC_VS : { return F( L::MX_F_OF ); }
					case MX_DC_VC : { return fNot( F( L::MX_F_OF ) ); }
					case MX_DC_PE : { return F( L::MX_F_PF ); }
					case MX_DC_PO : { return fNot( F( L::MX_F_PF ) ); }
					case MX_DC_LT : { return Test( CLsCode::MX_LO_BOOL_XOR, F( L::MX_F_SF ), F( L::MX_F_OF ) ); }
					case MX_DC_GE : { return Test( CLsCode::MX_LO_INT_EQUAL, F( L::MX_F_SF ), F( L::MX_F_OF ) ); }
					case MX_DC_LE : { return Test( CLsCode::MX_LO_BOOL_OR, F( L::MX_F_ZF ), Test( CLsCode::MX_LO_BOOL_XOR, F( L::MX_F_SF ), F( L::MX_F_OF ) ) ); }
					case MX_DC_GT : { return Test( CLsCode::MX_LO_BOOL_AND, fNot( F( L::MX_F_ZF ) ), Test( CLsCode::MX_LO_INT_EQUAL, F( L::MX_F_SF ), F( L::MX_F_OF ) ) ); }
					default : { return CLsCode::MX_VARNODE(); }
				}
			}

			/**
			 * Gets the destination of a branch.
			 *
			 * \return Returns the address.
			 **/
			uint64_t														Target() const {
				if ( m_diI.ui8TargetCount ) { return m_diI.ui64Targets[0]; }
				for ( size_t I = 0; I < m_diI.ui8OperandCount; ++I ) {
					if ( m_diI.oOperands[I].ui8Kind == MX_DOK_ADDRESS ) { return m_diI.oOperands[I].ui64Value; }
				}
				return m_diI.ui64NextAddress;
			}

			/**
			 * Gets the accumulator at a size (AL, AX, EAX, RAX).
			 *
			 * \param _ui32S The size.
			 * \return Returns the varnode.
			 **/
			CLsCode::MX_VARNODE												Acc( uint32_t _ui32S ) const { return Gpr( 0, _ui32S ); }

			/**
			 * Gets the value of a 16-bit-or-larger flags register image (PUSHF, LAHF).
			 *
			 * \param _ui32S The size (1 for LAHF).
			 * \return Returns the image.
			 **/
			CLsCode::MX_VARNODE												FlagsImage( uint32_t _ui32S ) {
				using L = CLsLifterX86;
				const uint32_t ui32Flags[] = { L::MX_F_CF, L::MX_F_PF, L::MX_F_AF, L::MX_F_ZF, L::MX_F_SF, L::MX_F_TF, L::MX_F_IF, L::MX_F_DF, L::MX_F_OF, L::MX_F_AC, L::MX_F_ID };
				const uint32_t ui32Bits[] = { 0, 2, 4, 6, 7, 8, 9, 10, 11, 18, 21 };
				CLsCode::MX_VARNODE vImg = K( 2, _ui32S );
				for ( size_t I = 0; I < 11; ++I ) {
					if ( ui32Bits[I] >= _ui32S * 8 ) { break; }
					const CLsCode::MX_VARNODE vBit = Bin( CLsCode::MX_LO_INT_LEFT, Fit( F( ui32Flags[I] ), _ui32S ), K( ui32Bits[I], _ui32S ) );
					vImg = Bin( CLsCode::MX_LO_INT_OR, vImg, vBit );
				}
				return vImg;
			}

			/**
			 * Sets the flags from a flags register image (POPF, SAHF).
			 *
			 * \param _vImg The image.
			 * \param _bAll False to set only SF, ZF, AF, PF, and CF (SAHF).
			 **/
			void															SetFlagsImage( const CLsCode::MX_VARNODE &_vImg, bool _bAll ) {
				using L = CLsLifterX86;
				const uint32_t ui32Flags[] = { L::MX_F_CF, L::MX_F_PF, L::MX_F_AF, L::MX_F_ZF, L::MX_F_SF, L::MX_F_TF, L::MX_F_IF, L::MX_F_DF, L::MX_F_OF, L::MX_F_AC, L::MX_F_ID };
				const uint32_t ui32Bits[] = { 0, 2, 4, 6, 7, 8, 9, 10, 11, 18, 21 };
				const size_t sCount = _bAll ? 11 : 5;
				for ( size_t I = 0; I < sCount; ++I ) {
					if ( ui32Bits[I] >= _vImg.ui32Size * 8 ) { break; }
					if ( ui32Flags[I] == L::MX_F_IF || ui32Flags[I] == L::MX_F_TF ) {
						if ( !(m_diI.ui64FlagsWritten & DecoderFlag( ui32Flags[I] )) ) { continue; }
					}
					SetF( ui32Flags[I], BitOf( _vImg, K( ui32Bits[I], _vImg.ui32Size ) ) );
				}
			}

			/**
			 * Binds the label that a shift by 0 branches to, first rewriting a 32-bit register destination in 64-bit code (which clears
			 *	its upper half even when nothing is shifted).
			 *
			 * \param _sZero The label that a shift by 0 branches to.
			 **/
			void															ZeroPath( size_t _sZero ) {
				const MX_DIS_OPERAND & doDst = m_diI.oOperands[0];
				if ( m_b64 && doDst.ui8Kind == MX_DOK_REGISTER && Size( 0 ) == 4 ) {
					const size_t sDone = m_lbB.Label();
					m_lbB.Goto( sDone );
					m_lbB.Bind( _sZero );
					Write( 0, Read( 0 ) );
					m_lbB.Bind( sDone );
					return;
				}
				m_lbB.Bind( _sZero );
			}

			/**
			 * Translates every operand, register, and flag the instruction writes as intrinsics named after the mnemonic.
			 **/
			void															Generic();

			/**
			 * Translates an addition or subtraction with flags.
			 *
			 * \param _bSub True for subtraction.
			 * \param _bCarry True to include the carry (ADC, SBB).
			 * \param _bWrite False for CMP.
			 **/
			void															AddSub( bool _bSub, bool _bCarry, bool _bWrite );

			/**
			 * Translates a logical operation with flags.
			 *
			 * \param _ui8Op The operation.
			 * \param _bWrite False for TEST.
			 **/
			void															Logic( uint8_t _ui8Op, bool _bWrite );

			/**
			 * Translates a shift or rotate.
			 **/
			void															Shift();

			/**
			 * Translates a double-precision shift (SHLD, SHRD).
			 *
			 * \param _bLeft True for SHLD.
			 **/
			void															ShiftDouble( bool _bLeft );

			/**
			 * Translates MUL, IMUL, DIV, and IDIV.
			 **/
			void															MulDiv();

			/**
			 * Translates a bit test (BT, BTS, BTR, BTC).
			 **/
			void															BitTest();

			/**
			 * Translates a string instruction with its repeat prefix.
			 **/
			void															String();

			/**
			 * Translates the SSE instructions that are spelled out.
			 *
			 * \return Returns false if the instruction is not one of them.
			 **/
			bool															Sse();

			/**
			 * Translates the BCD adjustments (DAA, DAS, AAA, AAS, AAM, AAD).
			 **/
			void															Bcd();
		};

		/**
		 * Translates every operand, register, and flag the instruction writes as intrinsics named after the mnemonic.
		 **/
		void CLiftX86::Generic() {
			m_lbB.Inexact();
			std::vector<CLsCode::MX_VARNODE> vIn;
			for ( size_t I = 0; I < m_diI.ui8OperandCount; ++I ) {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[I];
				if ( !(doOp.ui8Access & (MX_DAS_READ | MX_DAS_CONDITIONAL_READ)) && !(doOp.ui32Flags & MX_DOF_ADDRESS_ONLY) ) { continue; }
				if ( doOp.ui8Kind == MX_DOK_REGISTER || doOp.ui8Kind == MX_DOK_IMMEDIATE || doOp.ui8Kind == MX_DOK_MEMORY || doOp.ui8Kind == MX_DOK_PORT ) {
					const uint32_t ui32S = Size( I );
					if ( ui32S > CLsCode::MX_LS_MAX_BYTES ) { continue; }
					vIn.push_back( Read( I ) );
				}
			}
			for ( size_t I = 0; I < m_diI.ui8ReadCount; ++I ) {
				const MX_DIS_REGISTER & drReg = m_diI.rRead[I];
				if ( drReg.ui32Parent == CDisasmX86::MX_R_RFLAGS || drReg.ui32Parent == CDisasmX86::MX_R_RIP ) { continue; }
				bool bSeen = false;
				for ( size_t J = 0; J < m_diI.ui8OperandCount && !bSeen; ++J ) {
					const MX_DIS_OPERAND & doOp = m_diI.oOperands[J];
					bSeen = (doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui32Parent == drReg.ui32Parent) ||
						(doOp.ui8Kind == MX_DOK_MEMORY && (doOp.mMemory.rBase.ui32Parent == drReg.ui32Parent || doOp.mMemory.rIndex.ui32Parent == drReg.ui32Parent || doOp.mMemory.rSegment.ui32Parent == drReg.ui32Parent));
				}
				if ( !bSeen ) {
					const CLsCode::MX_VARNODE vReg = Reg( drReg );
					if ( vReg.Valid() && vReg.ui32Size <= CLsCode::MX_LS_MAX_BYTES ) { vIn.push_back( vReg ); }
				}
			}
			for ( uint32_t I = 0; I < CLsLifterX86::MX_F_TOTAL; ++I ) {
				if ( m_diI.ui64FlagsRead & DecoderFlag( I ) ) { vIn.push_back( F( I ) ); }
			}
			const uint32_t ui32Id = m_diI.ui32Mnemonic;
			uint32_t ui32Outputs = 0;
			auto fOut = [&]( const CLsCode::MX_VARNODE &_vOut ) {
				std::vector<CLsCode::MX_VARNODE> vArgs = vIn;
				if ( ui32Outputs ) { vArgs.insert( vArgs.begin(), K( ui32Outputs, 1 ) ); }
				m_lbB.Intrinsic( ui32Id, _vOut, vArgs );
				++ui32Outputs;
			};
			for ( size_t I = 0; I < m_diI.ui8OperandCount; ++I ) {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[I];
				if ( !(doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE)) ) { continue; }
				const uint32_t ui32S = Size( I );
				if ( ui32S > CLsCode::MX_LS_MAX_BYTES ) { continue; }
				if ( doOp.ui8Kind == MX_DOK_REGISTER ) {
					const CLsCode::MX_VARNODE vReg = Reg( doOp.rRegister );
					if ( !vReg.Valid() ) { continue; }
					const CLsCode::MX_VARNODE vT = m_lbB.Temp( ui32S );
					fOut( vT );
					Write( I, vT );
				}
				else if ( doOp.ui8Kind == MX_DOK_MEMORY ) {
					const CLsCode::MX_VARNODE vT = m_lbB.Temp( ui32S );
					fOut( vT );
					m_lbB.Store( Ea( doOp ), vT );
				}
			}
			for ( size_t I = 0; I < m_diI.ui8WrittenCount; ++I ) {
				const MX_DIS_REGISTER & drReg = m_diI.rWritten[I];
				if ( drReg.ui32Parent == CDisasmX86::MX_R_RFLAGS || drReg.ui32Parent == CDisasmX86::MX_R_RIP ) { continue; }
				bool bSeen = false;
				for ( size_t J = 0; J < m_diI.ui8OperandCount && !bSeen; ++J ) {
					const MX_DIS_OPERAND & doOp = m_diI.oOperands[J];
					bSeen = doOp.ui8Kind == MX_DOK_REGISTER && (doOp.ui8Access & (MX_DAS_WRITE | MX_DAS_CONDITIONAL_WRITE)) && doOp.rRegister.ui32Parent == drReg.ui32Parent;
				}
				if ( bSeen ) { continue; }
				const CLsCode::MX_VARNODE vReg = Reg( drReg );
				if ( !vReg.Valid() || vReg.ui32Size > CLsCode::MX_LS_MAX_BYTES ) { continue; }
				const CLsCode::MX_VARNODE vT = m_lbB.Temp( vReg.ui32Size );
				fOut( vT );
				WriteVar( vReg, vT );
			}
			for ( uint32_t I = 0; I < CLsLifterX86::MX_F_TOTAL; ++I ) {
				if ( !(m_diI.ui64FlagsWritten & DecoderFlag( I )) || (m_diI.ui64FlagsUndefined & DecoderFlag( I )) ) { continue; }
				fOut( F( I ) );
				m_ui32Done |= 1U << I;
			}
			if ( !ui32Outputs ) { fOut( CLsCode::MX_VARNODE() ); }
			switch ( m_diI.ui8Flow ) {
				case MX_DFL_JUMP : {}
				case MX_DFL_CALL : {}
				case MX_DFL_RETURN : {}
				case MX_DFL_RETURN_INTERRUPT : {
					const CLsCode::MX_VARNODE vT = m_lbB.Temp( 8 );
					fOut( vT );
					m_lbB.Op( m_diI.ui8Flow == MX_DFL_JUMP ? CLsCode::MX_LO_BRANCHIND : (m_diI.ui8Flow == MX_DFL_CALL ? CLsCode::MX_LO_CALLIND : CLsCode::MX_LO_RETURN), CLsCode::MX_VARNODE(), vT );
					break;
				}
				default : {}
			}
		}

		/**
		 * Translates an addition or subtraction with flags.
		 *
		 * \param _bSub True for subtraction.
		 * \param _bCarry True to include the carry (ADC, SBB).
		 * \param _bWrite False for CMP.
		 **/
		void CLiftX86::AddSub( bool _bSub, bool _bCarry, bool _bWrite ) {
			using L = CLsLifterX86;
			const uint32_t ui32S = Size( 0 );
			const CLsCode::MX_VARNODE vA = Keep( Read( 0 ) ), vB = Keep( Sext( Read( 1 ), ui32S ) );
			const uint8_t ui8Op = _bSub ? CLsCode::MX_LO_INT_SUB : CLsCode::MX_LO_INT_ADD;
			CLsCode::MX_VARNODE vRes = Bin( ui8Op, vA, vB );
			if ( _bCarry ) {
				const CLsCode::MX_VARNODE vCf = Fit( F( L::MX_F_CF ), ui32S );
				const CLsCode::MX_VARNODE vRes2 = Bin( ui8Op, vRes, vCf );
				const CLsCode::MX_VARNODE vC1 = _bSub ? Test( CLsCode::MX_LO_INT_LESS, vA, vB ) : Test( CLsCode::MX_LO_INT_CARRY, vA, vB );
				const CLsCode::MX_VARNODE vC2 = _bSub ? Test( CLsCode::MX_LO_INT_LESS, vRes, vCf ) : Test( CLsCode::MX_LO_INT_CARRY, vRes, vCf );
				SetF( L::MX_F_CF, Test( CLsCode::MX_LO_BOOL_OR, vC1, vC2 ) );
				const CLsCode::MX_VARNODE vOv = _bSub ? Bin( CLsCode::MX_LO_INT_AND, Bin( CLsCode::MX_LO_INT_XOR, vA, vB ), Bin( CLsCode::MX_LO_INT_XOR, vA, vRes2 ) ) :
					Bin( CLsCode::MX_LO_INT_AND, Bin( CLsCode::MX_LO_INT_XOR, vA, vRes2 ), Bin( CLsCode::MX_LO_INT_XOR, vB, vRes2 ) );
				SignF( L::MX_F_OF, vOv );
				vRes = vRes2;
			}
			else {
				SetF( L::MX_F_CF, _bSub ? Test( CLsCode::MX_LO_INT_LESS, vA, vB ) : Test( CLsCode::MX_LO_INT_CARRY, vA, vB ) );
				SetF( L::MX_F_OF, Test( _bSub ? CLsCode::MX_LO_INT_SBORROW : CLsCode::MX_LO_INT_SCARRY, vA, vB ) );
			}
			Af( vA, vB, vRes );
			Szp( vRes );
			if ( _bWrite ) { Write( 0, vRes ); }
		}

		/**
		 * Translates a logical operation with flags.
		 *
		 * \param _ui8Op The operation.
		 * \param _bWrite False for TEST.
		 **/
		void CLiftX86::Logic( uint8_t _ui8Op, bool _bWrite ) {
			using L = CLsLifterX86;
			const uint32_t ui32S = Size( 0 );
			const CLsCode::MX_VARNODE vRes = Bin( _ui8Op, Read( 0 ), Sext( Read( 1 ), ui32S ) );
			SetF( L::MX_F_CF, K( 0, 1 ) );
			SetF( L::MX_F_OF, K( 0, 1 ) );
			Szp( vRes );
			if ( _bWrite ) { Write( 0, vRes ); }
		}

		/**
		 * Translates a shift or rotate.
		 **/
		void CLiftX86::Shift() {
			using L = CLsLifterX86;
			const uint32_t ui32S = Size( 0 ), ui32Bits = ui32S * 8;
			const uint32_t ui32Mn = m_diI.ui32Mnemonic;
			const CLsCode::MX_VARNODE vCount0 = m_diI.ui8ExplicitOperands > 1 ? Fit( Read( 1 ), 1 ) : K( 1, 1 );
			const CLsCode::MX_VARNODE vCount = Bin( CLsCode::MX_LO_INT_AND, vCount0, K( ui32S == 8 ? 0x3F : 0x1F, 1 ) );
			const size_t sEnd = m_lbB.Label();
			const CLsCode::MX_VARNODE vA = Keep( Read( 0 ) );
			const bool bRcx = ui32Mn == CDisasmX86::MX_M_RCL || ui32Mn == CDisasmX86::MX_M_RCR;
			CLsCode::MX_VARNODE vC = vCount;
			if ( bRcx && ui32S < 4 ) { vC = Bin( CLsCode::MX_LO_INT_REM, vCount, K( ui32Bits + 1, 1 ) ); }
			m_lbB.GotoIf( sEnd, Test( CLsCode::MX_LO_INT_EQUAL, bRcx ? vC : vCount, K( 0, 1 ) ) );
			const CLsCode::MX_VARNODE vCs = Fit( vC, ui32S );
			CLsCode::MX_VARNODE vRes;
			switch ( ui32Mn ) {
				case CDisasmX86::MX_M_SHL : {}
				case CDisasmX86::MX_M_SAL : {
					vRes = Bin( CLsCode::MX_LO_INT_LEFT, vA, vCs );
					const CLsCode::MX_VARNODE vCf = BitOf( vA, Bin( CLsCode::MX_LO_INT_SUB, K( ui32Bits, ui32S ), vCs ) );
					SetF( L::MX_F_CF, vCf );
					SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, Test( CLsCode::MX_LO_INT_SLESS, vRes, K( 0, ui32S ) ), vCf ) );
					Szp( vRes );
					break;
				}
				case CDisasmX86::MX_M_SHR : {
					vRes = Bin( CLsCode::MX_LO_INT_RIGHT, vA, vCs );
					SetF( L::MX_F_CF, BitOf( vA, Bin( CLsCode::MX_LO_INT_SUB, vCs, K( 1, ui32S ) ) ) );
					SignF( L::MX_F_OF, vA );
					Szp( vRes );
					break;
				}
				case CDisasmX86::MX_M_SAR : {
					vRes = Bin( CLsCode::MX_LO_INT_SRIGHT, vA, vCs );
					SetF( L::MX_F_CF, Fit( Bin( CLsCode::MX_LO_INT_AND, Bin( CLsCode::MX_LO_INT_SRIGHT, vA, Bin( CLsCode::MX_LO_INT_SUB, vCs, K( 1, ui32S ) ) ), K( 1, ui32S ) ), 1 ) );
					SetF( L::MX_F_OF, K( 0, 1 ) );
					Szp( vRes );
					break;
				}
				case CDisasmX86::MX_M_ROL : {}
				case CDisasmX86::MX_M_ROR : {
					const CLsCode::MX_VARNODE vR = ui32S < 4 ? Bin( CLsCode::MX_LO_INT_REM, vCs, K( ui32Bits, ui32S ) ) : vCs;
					const CLsCode::MX_VARNODE vInv = Bin( CLsCode::MX_LO_INT_SUB, K( ui32Bits, ui32S ), vR );
					const bool bLeft = ui32Mn == CDisasmX86::MX_M_ROL;
					vRes = Bin( CLsCode::MX_LO_INT_OR, Bin( bLeft ? CLsCode::MX_LO_INT_LEFT : CLsCode::MX_LO_INT_RIGHT, vA, vR ), Bin( bLeft ? CLsCode::MX_LO_INT_RIGHT : CLsCode::MX_LO_INT_LEFT, vA, vInv ) );
					const CLsCode::MX_VARNODE vMsb = Test( CLsCode::MX_LO_INT_SLESS, vRes, K( 0, ui32S ) );
					if ( bLeft ) {
						const CLsCode::MX_VARNODE vCf = Fit( Bin( CLsCode::MX_LO_INT_AND, vRes, K( 1, ui32S ) ), 1 );
						SetF( L::MX_F_CF, vCf );
						SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, vMsb, vCf ) );
					}
					else {
						SetF( L::MX_F_CF, vMsb );
						SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, vMsb, BitOf( vRes, K( ui32Bits - 2, ui32S ) ) ) );
					}
					break;
				}
				default : {
					const uint32_t ui32W = ui32S + 1;
					const CLsCode::MX_VARNODE vV = m_lbB.Binary( CLsCode::MX_LO_PIECE, ui32W, F( L::MX_F_CF ), vA );
					const CLsCode::MX_VARNODE vCw = Fit( vC, ui32W );
					const CLsCode::MX_VARNODE vInv = Bin( CLsCode::MX_LO_INT_SUB, K( ui32Bits + 1, ui32W ), vCw );
					const bool bLeft = ui32Mn == CDisasmX86::MX_M_RCL;
					CLsCode::MX_VARNODE vW = Bin( CLsCode::MX_LO_INT_OR, Bin( bLeft ? CLsCode::MX_LO_INT_LEFT : CLsCode::MX_LO_INT_RIGHT, vV, vCw ), Bin( bLeft ? CLsCode::MX_LO_INT_RIGHT : CLsCode::MX_LO_INT_LEFT, vV, vInv ) );
					const CLsCode::MX_VARNODE vMask = m_lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32W, Bin( CLsCode::MX_LO_INT_LEFT, m_lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32W, K( 0, ui32W ) ), K( ui32Bits + 1, ui32W ) ) );
					vW = Bin( CLsCode::MX_LO_INT_AND, vW, vMask );
					vRes = Fit( vW, ui32S );
					const CLsCode::MX_VARNODE vCf = Fit( Bin( CLsCode::MX_LO_INT_AND, Bin( CLsCode::MX_LO_INT_RIGHT, vW, K( ui32Bits, ui32W ) ), K( 1, ui32W ) ), 1 );
					const CLsCode::MX_VARNODE vMsb = Test( CLsCode::MX_LO_INT_SLESS, vRes, K( 0, ui32S ) );
					SetF( L::MX_F_CF, vCf );
					if ( bLeft ) { SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, vMsb, vCf ) ); }
					else { SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, vMsb, BitOf( vRes, K( ui32Bits - 2, ui32S ) ) ) ); }
				}
			}
			Undefined();
			Write( 0, vRes );
			ZeroPath( sEnd );
		}

		/**
		 * Translates a double-precision shift (SHLD, SHRD).
		 *
		 * \param _bLeft True for SHLD.
		 **/
		void CLiftX86::ShiftDouble( bool _bLeft ) {
			using L = CLsLifterX86;
			const uint32_t ui32S = Size( 0 ), ui32Bits = ui32S * 8;
			const CLsCode::MX_VARNODE vCount = Bin( CLsCode::MX_LO_INT_AND, Fit( Read( 2 ), 1 ), K( ui32S == 8 ? 0x3F : 0x1F, 1 ) );
			const size_t sEnd = m_lbB.Label();
			m_lbB.GotoIf( sEnd, Test( CLsCode::MX_LO_INT_EQUAL, vCount, K( 0, 1 ) ) );
			const CLsCode::MX_VARNODE vA = Keep( Read( 0 ) ), vB = Keep( Read( 1 ) );
			const CLsCode::MX_VARNODE vW = _bLeft ? m_lbB.Binary( CLsCode::MX_LO_PIECE, ui32S * 2, vA, vB ) : m_lbB.Binary( CLsCode::MX_LO_PIECE, ui32S * 2, vB, vA );
			const CLsCode::MX_VARNODE vCw = Fit( vCount, ui32S * 2 );
			CLsCode::MX_VARNODE vRes;
			if ( _bLeft ) {
				vRes = Part( Bin( CLsCode::MX_LO_INT_LEFT, vW, vCw ), ui32S, ui32S );
				SetF( L::MX_F_CF, BitOf( vA, Bin( CLsCode::MX_LO_INT_SUB, K( ui32Bits, ui32S ), Fit( vCount, ui32S ) ) ) );
			}
			else {
				vRes = Fit( Bin( CLsCode::MX_LO_INT_RIGHT, vW, vCw ), ui32S );
				SetF( L::MX_F_CF, BitOf( vA, Bin( CLsCode::MX_LO_INT_SUB, Fit( vCount, ui32S ), K( 1, ui32S ) ) ) );
			}
			SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_XOR, Test( CLsCode::MX_LO_INT_SLESS, vRes, K( 0, ui32S ) ), Test( CLsCode::MX_LO_INT_SLESS, vA, K( 0, ui32S ) ) ) );
			Szp( vRes );
			Undefined();
			Write( 0, vRes );
			ZeroPath( sEnd );
		}

		/**
		 * Translates MUL, IMUL, DIV, and IDIV.
		 **/
		void CLiftX86::MulDiv() {
			using L = CLsLifterX86;
			const uint32_t ui32Mn = m_diI.ui32Mnemonic;
			const bool bSigned = ui32Mn == CDisasmX86::MX_M_IMUL || ui32Mn == CDisasmX86::MX_M_IDIV;
			if ( ui32Mn == CDisasmX86::MX_M_IMUL && m_diI.ui8ExplicitOperands >= 2 ) {
				const uint32_t ui32S = Size( 0 );
				const CLsCode::MX_VARNODE vA = m_diI.ui8ExplicitOperands >= 3 ? Read( 1 ) : Read( 0 );
				const CLsCode::MX_VARNODE vB = m_diI.ui8ExplicitOperands >= 3 ? Sext( Read( 2 ), ui32S ) : Sext( Read( 1 ), ui32S );
				const CLsCode::MX_VARNODE vFull = m_lbB.Binary( CLsCode::MX_LO_INT_MULT, ui32S * 2, Sext( vA, ui32S * 2 ), Sext( vB, ui32S * 2 ) );
				const CLsCode::MX_VARNODE vLow = Fit( vFull, ui32S );
				const CLsCode::MX_VARNODE vOv = Test( CLsCode::MX_LO_INT_NOTEQUAL, vFull, Sext( vLow, ui32S * 2 ) );
				SetF( L::MX_F_CF, vOv );
				SetF( L::MX_F_OF, vOv );
				Undefined();
				Write( 0, vLow );
				return;
			}
			const uint32_t ui32S = Size( 0 );
			const CLsCode::MX_VARNODE vSrc = Keep( Read( 0 ) );
			const bool bMul = ui32Mn == CDisasmX86::MX_M_MUL || ui32Mn == CDisasmX86::MX_M_IMUL;
			const CLsCode::MX_VARNODE vLoReg = ui32S == 1 ? Gpr( 0, 1 ) : Acc( ui32S );
			const CLsCode::MX_VARNODE vHiReg = ui32S == 1 ? CLsCode::Reg( Gpr( 0, 1 ).ui64Offset + 1, 1 ) : Gpr( 2, ui32S );
			if ( bMul ) {
				const CLsCode::MX_VARNODE vA2 = bSigned ? Sext( Acc( ui32S ), ui32S * 2 ) : Fit( Acc( ui32S ), ui32S * 2 );
				const CLsCode::MX_VARNODE vB2 = bSigned ? Sext( vSrc, ui32S * 2 ) : Fit( vSrc, ui32S * 2 );
				const CLsCode::MX_VARNODE vFull = Bin( CLsCode::MX_LO_INT_MULT, vA2, vB2 );
				const CLsCode::MX_VARNODE vLow = Fit( vFull, ui32S ), vHigh = Part( vFull, ui32S, ui32S );
				const CLsCode::MX_VARNODE vOv = bSigned ? Test( CLsCode::MX_LO_INT_NOTEQUAL, vFull, Sext( vLow, ui32S * 2 ) ) : Test( CLsCode::MX_LO_INT_NOTEQUAL, vHigh, K( 0, ui32S ) );
				SetF( L::MX_F_CF, vOv );
				SetF( L::MX_F_OF, vOv );
				Undefined();
				if ( ui32S == 1 ) { m_lbB.Copy( Gpr( 0, 2 ), vFull ); }
				else {
					WriteVar( vLoReg, vLow );
					WriteVar( vHiReg, vHigh );
				}
				return;
			}
			const size_t sErr = m_lbB.Label(), sEnd = m_lbB.Label();
			m_lbB.GotoIf( sErr, Test( CLsCode::MX_LO_INT_EQUAL, vSrc, K( 0, ui32S ) ) );
			const CLsCode::MX_VARNODE vDividend = ui32S == 1 ? Keep( Gpr( 0, 2 ) ) : m_lbB.Binary( CLsCode::MX_LO_PIECE, ui32S * 2, Gpr( 2, ui32S ), Acc( ui32S ) );
			const CLsCode::MX_VARNODE vDiv2 = bSigned ? Sext( vSrc, ui32S * 2 ) : Fit( vSrc, ui32S * 2 );
			const CLsCode::MX_VARNODE vQ = Bin( bSigned ? CLsCode::MX_LO_INT_SDIV : CLsCode::MX_LO_INT_DIV, vDividend, vDiv2 );
			const CLsCode::MX_VARNODE vR = Bin( bSigned ? CLsCode::MX_LO_INT_SREM : CLsCode::MX_LO_INT_REM, vDividend, vDiv2 );
			const CLsCode::MX_VARNODE vQLow = Fit( vQ, ui32S );
			const CLsCode::MX_VARNODE vBad = bSigned ? Test( CLsCode::MX_LO_INT_NOTEQUAL, vQ, Sext( vQLow, ui32S * 2 ) ) : Test( CLsCode::MX_LO_INT_NOTEQUAL, Part( vQ, ui32S, ui32S ), K( 0, ui32S ) );
			m_lbB.GotoIf( sErr, vBad );
			Undefined();
			WriteVar( vLoReg, vQLow );
			WriteVar( vHiReg, Fit( vR, ui32S ) );
			m_lbB.Goto( sEnd );
			m_lbB.Bind( sErr );
			m_lbB.Intrinsic( CLsCode::MX_LI_DIVIDE_ERROR, CLsCode::MX_VARNODE(), std::vector<CLsCode::MX_VARNODE>() );
			m_lbB.Bind( sEnd );
		}

		/**
		 * Translates a bit test (BT, BTS, BTR, BTC).
		 **/
		void CLiftX86::BitTest() {
			using L = CLsLifterX86;
			const uint32_t ui32S = Size( 0 ), ui32Bits = ui32S * 8;
			const MX_DIS_OPERAND & doBase = m_diI.oOperands[0];
			const MX_DIS_OPERAND & doOff = m_diI.oOperands[1];
			const CLsCode::MX_VARNODE vOff = Keep( Read( 1, doOff.ui8Kind == MX_DOK_REGISTER ? Size( 1 ) : ui32S ) );
			const CLsCode::MX_VARNODE vBit = Bin( CLsCode::MX_LO_INT_AND, Fit( vOff, ui32S ), K( ui32Bits - 1, ui32S ) );
			CLsCode::MX_VARNODE vAddr, vA;
			if ( doBase.ui8Kind == MX_DOK_MEMORY ) {
				if ( doOff.ui8Kind == MX_DOK_REGISTER ) {
					const uint32_t ui32Asz = doBase.mMemory.ui16AddressBits ? std::max<uint32_t>( doBase.mMemory.ui16AddressBits / 8, 2 ) : m_ui32Asz;
					uint32_t ui32Log = 0;
					while ( (1U << ui32Log) < ui32Bits ) { ++ui32Log; }
					const CLsCode::MX_VARNODE vWords = Bin( CLsCode::MX_LO_INT_SRIGHT, Sext( vOff, 8 ), K( ui32Log, 8 ) );
					const CLsCode::MX_VARNODE vDisp = Bin( CLsCode::MX_LO_INT_MULT, vWords, K( ui32S, 8 ) );
					vAddr = Fit( Bin( CLsCode::MX_LO_INT_ADD, Fit( Ea( doBase, false ), ui32Asz ), Fit( vDisp, ui32Asz ) ), 8 );
					const MX_DIS_REGISTER & drSeg = doBase.mMemory.rSegment;
					if ( drSeg.ui32Id == CDisasmX86::MX_R_FS || drSeg.ui32Id == CDisasmX86::MX_R_GS ) { vAddr = Bin( CLsCode::MX_LO_INT_ADD, vAddr, m_llL.SegmentBase( drSeg.ui32Id == CDisasmX86::MX_R_GS ) ); }
				}
				else { vAddr = OpEa( 0 ); }
				vA = m_lbB.Load( ui32S, vAddr );
			}
			else { vA = Keep( Read( 0 ) ); }
			SetF( L::MX_F_CF, BitOf( vA, vBit ) );
			const CLsCode::MX_VARNODE vMask = Bin( CLsCode::MX_LO_INT_LEFT, K( 1, ui32S ), vBit );
			CLsCode::MX_VARNODE vRes;
			switch ( m_diI.ui32Mnemonic ) {
				case CDisasmX86::MX_M_BTS : { vRes = Bin( CLsCode::MX_LO_INT_OR, vA, vMask ); break; }
				case CDisasmX86::MX_M_BTR : { vRes = Bin( CLsCode::MX_LO_INT_AND, vA, m_lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S, vMask ) ); break; }
				case CDisasmX86::MX_M_BTC : { vRes = Bin( CLsCode::MX_LO_INT_XOR, vA, vMask ); break; }
				default : {}
			}
			Undefined();
			if ( !vRes.Valid() ) { return; }
			if ( doBase.ui8Kind == MX_DOK_MEMORY ) { m_lbB.Store( vAddr, vRes ); }
			else { Write( 0, vRes ); }
		}

		/**
		 * Translates a string instruction with its repeat prefix.
		 **/
		void CLiftX86::String() {
			using L = CLsLifterX86;
			const uint32_t ui32Mn = m_diI.ui32Mnemonic;
			const bool bRep = m_diI.HasPrefix( MX_DPK_REP ) || m_diI.HasPrefix( MX_DPK_REPNE );
			const bool bRepNe = m_diI.HasPrefix( MX_DPK_REPNE );
			const bool bCompare = (ui32Mn >= CDisasmX86::MX_M_CMPSB && ui32Mn <= CDisasmX86::MX_M_CMPSQ) || (ui32Mn >= CDisasmX86::MX_M_SCASB && ui32Mn <= CDisasmX86::MX_M_SCASQ);
			uint32_t ui32Asz = m_ui32Asz;
			uint32_t ui32E = 1;
			const MX_DIS_OPERAND * pdoDst = nullptr, * pdoSrc = nullptr;
			size_t sDst = SIZE_MAX, sSrc = SIZE_MAX;
			for ( size_t I = 0; I < m_diI.ui8OperandCount; ++I ) {
				const MX_DIS_OPERAND & doOp = m_diI.oOperands[I];
				if ( doOp.ui8Kind == MX_DOK_MEMORY ) {
					if ( doOp.mMemory.ui16AddressBits ) { ui32Asz = doOp.mMemory.ui16AddressBits / 8; }
					ui32E = Size( I );
					if ( doOp.ui32Flags & MX_DOF_STRING_DESTINATION ) {
						pdoDst = &doOp;
						sDst = I;
					}
					else {
						pdoSrc = &doOp;
						sSrc = I;
					}
				}
				else if ( doOp.ui8Kind == MX_DOK_REGISTER ) { ui32E = Size( I ); }
			}
			if ( !pdoDst && !pdoSrc ) {
				Generic();
				return;
			}
			const CLsCode::MX_VARNODE vCx = Gpr( 1, ui32Asz ), vSi = Gpr( 6, ui32Asz ), vDi = Gpr( 7, ui32Asz );
			const CLsCode::MX_VARNODE vDelta = Bin( CLsCode::MX_LO_INT_SUB, K( ui32E, ui32Asz ), Bin( CLsCode::MX_LO_INT_MULT, Fit( F( L::MX_F_DF ), ui32Asz ), K( ui32E * 2, ui32Asz ) ) );
			const size_t sTop = m_lbB.Label(), sEnd = m_lbB.Label();
			m_lbB.Bind( sTop );
			if ( bRep ) { m_lbB.GotoIf( sEnd, Test( CLsCode::MX_LO_INT_EQUAL, vCx, K( 0, ui32Asz ) ) ); }
			const bool bIoIn = ui32Mn == CDisasmX86::MX_M_INSB || ui32Mn == CDisasmX86::MX_M_INSW || ui32Mn == CDisasmX86::MX_M_INSD;
			const bool bIoOut = ui32Mn == CDisasmX86::MX_M_OUTSB || ui32Mn == CDisasmX86::MX_M_OUTSW || ui32Mn == CDisasmX86::MX_M_OUTSD;
			const CLsCode::MX_VARNODE vPort = Fit( Gpr( 2, 2 ), 8 );
			if ( ui32Mn >= CDisasmX86::MX_M_MOVSB && ui32Mn <= CDisasmX86::MX_M_MOVSQ && pdoDst && pdoSrc ) {
				m_lbB.Store( Ea( (*pdoDst) ), m_lbB.Load( ui32E, Ea( (*pdoSrc) ) ) );
			}
			else if ( ui32Mn >= CDisasmX86::MX_M_STOSB && ui32Mn <= CDisasmX86::MX_M_STOSQ && pdoDst ) { m_lbB.Store( Ea( (*pdoDst) ), Acc( ui32E ) ); }
			else if ( ui32Mn >= CDisasmX86::MX_M_LODSB && ui32Mn <= CDisasmX86::MX_M_LODSQ && pdoSrc ) { WriteVar( Acc( ui32E ), m_lbB.Load( ui32E, Ea( (*pdoSrc) ) ) ); }
			else if ( bIoIn && pdoDst ) { m_lbB.Store( Ea( (*pdoDst) ), m_lbB.Load( ui32E, vPort, CLsCode::MX_LS_IO ) ); }
			else if ( bIoOut && pdoSrc ) { m_lbB.Store( vPort, m_lbB.Load( ui32E, Ea( (*pdoSrc) ) ), CLsCode::MX_LS_IO ); }
			else if ( bCompare ) {
				const bool bScas = ui32Mn >= CDisasmX86::MX_M_SCASB;
				const CLsCode::MX_VARNODE vA = bScas ? Acc( ui32E ) : (pdoSrc ? m_lbB.Load( ui32E, Ea( (*pdoSrc) ) ) : Acc( ui32E ));
				const CLsCode::MX_VARNODE vB = pdoDst ? m_lbB.Load( ui32E, Ea( (*pdoDst) ) ) : Acc( ui32E );
				const CLsCode::MX_VARNODE vRes = Bin( CLsCode::MX_LO_INT_SUB, vA, vB );
				SetF( L::MX_F_CF, Test( CLsCode::MX_LO_INT_LESS, vA, vB ) );
				SetF( L::MX_F_OF, Test( CLsCode::MX_LO_INT_SBORROW, vA, vB ) );
				Af( vA, vB, vRes );
				Szp( vRes );
			}
			if ( pdoSrc ) { WriteVar( vSi, Bin( CLsCode::MX_LO_INT_ADD, vSi, vDelta ) ); }
			if ( pdoDst ) { WriteVar( vDi, Bin( CLsCode::MX_LO_INT_ADD, vDi, vDelta ) ); }
			if ( bRep ) {
				WriteVar( vCx, Bin( CLsCode::MX_LO_INT_SUB, vCx, K( 1, ui32Asz ) ) );
				if ( bCompare ) {
					m_lbB.GotoIf( sEnd, bRepNe ? F( L::MX_F_ZF ) : m_lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, F( L::MX_F_ZF ) ) );
				}
				m_lbB.Goto( sTop );
			}
			m_lbB.Bind( sEnd );
			(void)sDst;
			(void)sSrc;
		}


		/**
		 * Translates the SSE instructions that are spelled out.
		 *
		 * \return Returns false if the instruction is not one of them.
		 **/
		bool CLiftX86::Sse() {
			using L = CLsLifterX86;
			using X = CDisasmX86;
			if ( m_diI.HasPrefix( MX_DPK_VEX2 ) || m_diI.HasPrefix( MX_DPK_VEX3 ) || m_diI.HasPrefix( MX_DPK_EVEX ) || m_diI.HasPrefix( MX_DPK_XOP ) ) { return false; }
			if ( m_diI.ui8OperandCount < 2 ) { return false; }
			const uint32_t ui32Mn = m_diI.ui32Mnemonic;
			const MX_DIS_OPERAND & doDst = m_diI.oOperands[0];
			const MX_DIS_OPERAND & doSrc = m_diI.oOperands[1];
			auto fLow = [&]( const MX_DIS_OPERAND &_doOp, uint32_t _ui32E ) -> CLsCode::MX_VARNODE {
				if ( _doOp.ui8Kind == MX_DOK_REGISTER ) {
					const CLsCode::MX_VARNODE vReg = Reg( _doOp.rRegister );
					return CLsCode::Reg( vReg.ui64Offset, std::min( _ui32E, vReg.ui32Size ) );
				}
				if ( _doOp.ui8Kind == MX_DOK_MEMORY ) { return m_lbB.Load( _ui32E, Ea( _doOp ) ); }
				return CLsCode::MX_VARNODE();
			};
			auto fIsVec = []( const MX_DIS_OPERAND &_doOp ) { return _doOp.ui8Kind == MX_DOK_REGISTER && (_doOp.rRegister.ui8Class == MX_DRC_VECTOR || _doOp.rRegister.ui8Class == MX_DRC_MMX); };
			uint32_t ui32E = 0;
			uint8_t ui8Op = CLsCode::MX_LO_TOTAL;
			switch ( ui32Mn ) {
				case X::MX_M_MOVAPS : {}
				case X::MX_M_MOVUPS : {}
				case X::MX_M_MOVAPD : {}
				case X::MX_M_MOVUPD : {}
				case X::MX_M_MOVDQA : {}
				case X::MX_M_MOVDQU : {
					Write( 0, Read( 1, Size( 0 ) ) );
					return true;
				}
				case X::MX_M_MOVD : {}
				case X::MX_M_MOVQ : {
					const uint32_t ui32D = (ui32Mn == X::MX_M_MOVD) ? 4 : 8;
					if ( fIsVec( doDst ) ) {
						const CLsCode::MX_VARNODE vReg = Reg( doDst.rRegister );
						const uint32_t ui32Full = doDst.rRegister.ui8Class == MX_DRC_MMX ? 8 : 16;
						m_lbB.Copy( CLsCode::Reg( vReg.ui64Offset, ui32Full ), Fit( fLow( doSrc, ui32D ), ui32Full ) );
					}
					else { Write( 0, fLow( doSrc, ui32D ) ); }
					return true;
				}
				case X::MX_M_MOVSS : {}
				case X::MX_M_MOVSD2 : {
					ui32E = ui32Mn == X::MX_M_MOVSS ? 4 : 8;
					if ( doSrc.ui8Kind == MX_DOK_MEMORY ) {
						const CLsCode::MX_VARNODE vReg = Reg( doDst.rRegister );
						m_lbB.Copy( CLsCode::Reg( vReg.ui64Offset, 16 ), Fit( fLow( doSrc, ui32E ), 16 ) );
					}
					else if ( doDst.ui8Kind == MX_DOK_MEMORY ) { m_lbB.Store( Ea( doDst ), fLow( doSrc, ui32E ) ); }
					else { m_lbB.Copy( fLow( doDst, ui32E ), fLow( doSrc, ui32E ) ); }
					return true;
				}
				case X::MX_M_ADDSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_ADD; break; }
				case X::MX_M_ADDSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_ADD; break; }
				case X::MX_M_SUBSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_SUB; break; }
				case X::MX_M_SUBSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_SUB; break; }
				case X::MX_M_MULSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_MULT; break; }
				case X::MX_M_MULSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_MULT; break; }
				case X::MX_M_DIVSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_DIV; break; }
				case X::MX_M_DIVSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_DIV; break; }
				case X::MX_M_SQRTSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_SQRT; break; }
				case X::MX_M_SQRTSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_SQRT; break; }
				case X::MX_M_MINSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_LESS; break; }
				case X::MX_M_MINSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_LESS; break; }
				case X::MX_M_MAXSS : { ui32E = 4; ui8Op = CLsCode::MX_LO_FLOAT_LESSEQUAL; break; }
				case X::MX_M_MAXSD : { ui32E = 8; ui8Op = CLsCode::MX_LO_FLOAT_LESSEQUAL; break; }
				case X::MX_M_COMISS : {}
				case X::MX_M_UCOMISS : {}
				case X::MX_M_COMISD : {}
				case X::MX_M_UCOMISD : {
					ui32E = (ui32Mn == X::MX_M_COMISS || ui32Mn == X::MX_M_UCOMISS) ? 4 : 8;
					const CLsCode::MX_VARNODE vA = fLow( doDst, ui32E ), vB = fLow( doSrc, ui32E );
					const CLsCode::MX_VARNODE vUn = Test( CLsCode::MX_LO_BOOL_OR, m_lbB.Unary( CLsCode::MX_LO_FLOAT_NAN, 1, vA ), m_lbB.Unary( CLsCode::MX_LO_FLOAT_NAN, 1, vB ) );
					SetF( L::MX_F_ZF, Test( CLsCode::MX_LO_BOOL_OR, vUn, Test( CLsCode::MX_LO_FLOAT_EQUAL, vA, vB ) ) );
					SetF( L::MX_F_PF, vUn );
					SetF( L::MX_F_CF, Test( CLsCode::MX_LO_BOOL_OR, vUn, Test( CLsCode::MX_LO_FLOAT_LESS, vA, vB ) ) );
					SetF( L::MX_F_OF, K( 0, 1 ) );
					SetF( L::MX_F_SF, K( 0, 1 ) );
					SetF( L::MX_F_AF, K( 0, 1 ) );
					return true;
				}
				case X::MX_M_CVTSI2SS : {}
				case X::MX_M_CVTSI2SD : {
					ui32E = ui32Mn == X::MX_M_CVTSI2SS ? 4 : 8;
					const CLsCode::MX_VARNODE vReg = Reg( doDst.rRegister );
					m_lbB.Op( CLsCode::MX_LO_FLOAT_INT2FLOAT, CLsCode::Reg( vReg.ui64Offset, ui32E ), Read( 1 ) );
					return true;
				}
				case X::MX_M_CVTTSS2SI : {}
				case X::MX_M_CVTTSD2SI : {}
				case X::MX_M_CVTSS2SI : {}
				case X::MX_M_CVTSD2SI : {
					ui32E = (ui32Mn == X::MX_M_CVTTSS2SI || ui32Mn == X::MX_M_CVTSS2SI) ? 4 : 8;
					CLsCode::MX_VARNODE vF = fLow( doSrc, ui32E );
					if ( ui32Mn == X::MX_M_CVTSS2SI || ui32Mn == X::MX_M_CVTSD2SI ) { vF = m_lbB.Unary( CLsCode::MX_LO_FLOAT_ROUND, ui32E, vF ); }
					Write( 0, m_lbB.Unary( CLsCode::MX_LO_FLOAT_TRUNC, Size( 0 ), vF ) );
					return true;
				}
				case X::MX_M_CVTSS2SD : {
					m_lbB.Op( CLsCode::MX_LO_FLOAT_FLOAT2FLOAT, fLow( doDst, 8 ), fLow( doSrc, 4 ) );
					return true;
				}
				case X::MX_M_CVTSD2SS : {
					m_lbB.Op( CLsCode::MX_LO_FLOAT_FLOAT2FLOAT, fLow( doDst, 4 ), fLow( doSrc, 8 ) );
					return true;
				}
				case X::MX_M_PXOR : {}
				case X::MX_M_XORPS : {}
				case X::MX_M_XORPD : { ui8Op = CLsCode::MX_LO_INT_XOR; break; }
				case X::MX_M_PAND : {}
				case X::MX_M_ANDPS : {}
				case X::MX_M_ANDPD : { ui8Op = CLsCode::MX_LO_INT_AND; break; }
				case X::MX_M_POR : {}
				case X::MX_M_ORPS : {}
				case X::MX_M_ORPD : { ui8Op = CLsCode::MX_LO_INT_OR; break; }
				case X::MX_M_PANDN : {}
				case X::MX_M_ANDNPS : {}
				case X::MX_M_ANDNPD : { ui8Op = CLsCode::MX_LO_INT_NOT; break; }
				default : { return false; }
			}
			if ( !ui32E ) {
				const uint32_t ui32S = Size( 0 );
				if ( !fIsVec( doDst ) || ui32S > 16 ) { return false; }
				const CLsCode::MX_VARNODE vA = Read( 0, ui32S ), vB = Read( 1, ui32S );
				const CLsCode::MX_VARNODE vRes = ui8Op == CLsCode::MX_LO_INT_NOT ? Bin( CLsCode::MX_LO_INT_AND, m_lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S, vA ), vB ) : Bin( ui8Op, vA, vB );
				Write( 0, vRes );
				return true;
			}
			if ( !fIsVec( doDst ) ) { return false; }
			const CLsCode::MX_VARNODE vA = Keep( fLow( doDst, ui32E ) ), vB = Keep( fLow( doSrc, ui32E ) );
			CLsCode::MX_VARNODE vRes;
			if ( ui8Op == CLsCode::MX_LO_FLOAT_SQRT ) { vRes = m_lbB.Unary( ui8Op, ui32E, vB ); }
			else if ( ui8Op == CLsCode::MX_LO_FLOAT_LESS ) { vRes = Select( Test( CLsCode::MX_LO_FLOAT_LESS, vA, vB ), vA, vB ); }
			else if ( ui8Op == CLsCode::MX_LO_FLOAT_LESSEQUAL ) { vRes = Select( Test( CLsCode::MX_LO_FLOAT_LESS, vB, vA ), vA, vB ); }
			else { vRes = m_lbB.Binary( ui8Op, ui32E, vA, vB ); }
			m_lbB.Copy( fLow( doDst, ui32E ), vRes );
			return true;
		}

		/**
		 * Translates the BCD adjustments (DAA, DAS, AAA, AAS, AAM, AAD).
		 **/
		void CLiftX86::Bcd() {
			using L = CLsLifterX86;
			using X = CDisasmX86;
			const CLsCode::MX_VARNODE vAl = Gpr( 0, 1 ), vAh = CLsCode::Reg( Gpr( 0, 1 ).ui64Offset + 1, 1 ), vAx = Gpr( 0, 2 );
			const CLsCode::MX_VARNODE vAl0 = Keep( vAl ), vCf0 = Keep( F( L::MX_F_CF ) );
			const CLsCode::MX_VARNODE vLowFix = Test( CLsCode::MX_LO_BOOL_OR, Test( CLsCode::MX_LO_INT_LESS, K( 9, 1 ), Bin( CLsCode::MX_LO_INT_AND, vAl0, K( 0x0F, 1 ) ) ), F( L::MX_F_AF ) );
			switch ( m_diI.ui32Mnemonic ) {
				case X::MX_M_DAA : {}
				case X::MX_M_DAS : {
					const bool bAdd = m_diI.ui32Mnemonic == X::MX_M_DAA;
					const CLsCode::MX_VARNODE vHighFix = Test( CLsCode::MX_LO_BOOL_OR, Test( CLsCode::MX_LO_INT_LESS, K( 0x99, 1 ), vAl0 ), vCf0 );
					const uint8_t ui8Op = bAdd ? CLsCode::MX_LO_INT_ADD : CLsCode::MX_LO_INT_SUB;
					const CLsCode::MX_VARNODE vAl1 = Bin( ui8Op, vAl0, Bin( CLsCode::MX_LO_INT_MULT, vLowFix, K( 6, 1 ) ) );
					const CLsCode::MX_VARNODE vAl2 = Bin( ui8Op, vAl1, Bin( CLsCode::MX_LO_INT_MULT, vHighFix, K( 0x60, 1 ) ) );
					SetF( L::MX_F_AF, vLowFix );
					if ( bAdd ) { SetF( L::MX_F_CF, vHighFix ); }
					else { SetF( L::MX_F_CF, Test( CLsCode::MX_LO_BOOL_OR, vHighFix, Test( CLsCode::MX_LO_BOOL_AND, vLowFix, Test( CLsCode::MX_LO_INT_LESS, vAl0, K( 6, 1 ) ) ) ) ); }
					m_lbB.Copy( vAl, vAl2 );
					Szp( vAl );
					break;
				}
				case X::MX_M_AAA : {}
				case X::MX_M_AAS : {
					const bool bAdd = m_diI.ui32Mnemonic == X::MX_M_AAA;
					const CLsCode::MX_VARNODE vFix2 = Fit( vLowFix, 2 );
					if ( bAdd ) { m_lbB.Op( CLsCode::MX_LO_INT_ADD, vAx, vAx, Bin( CLsCode::MX_LO_INT_MULT, vFix2, K( 0x106, 2 ) ) ); }
					else {
						m_lbB.Op( CLsCode::MX_LO_INT_SUB, vAx, vAx, Bin( CLsCode::MX_LO_INT_MULT, vFix2, K( 6, 2 ) ) );
						m_lbB.Op( CLsCode::MX_LO_INT_SUB, vAh, vAh, vLowFix );
					}
					SetF( L::MX_F_AF, vLowFix );
					SetF( L::MX_F_CF, vLowFix );
					m_lbB.Op( CLsCode::MX_LO_INT_AND, vAl, vAl, K( 0x0F, 1 ) );
					break;
				}
				case X::MX_M_AAM : {
					const CLsCode::MX_VARNODE vBase = m_diI.ui8ExplicitOperands ? Fit( Read( 0 ), 1 ) : K( 10, 1 );
					const size_t sErr = m_lbB.Label(), sEnd = m_lbB.Label();
					m_lbB.GotoIf( sErr, Test( CLsCode::MX_LO_INT_EQUAL, vBase, K( 0, 1 ) ) );
					const CLsCode::MX_VARNODE vQ = Bin( CLsCode::MX_LO_INT_DIV, vAl0, vBase );
					m_lbB.Op( CLsCode::MX_LO_INT_REM, vAl, vAl0, vBase );
					m_lbB.Copy( vAh, vQ );
					Szp( vAl );
					Undefined();
					m_lbB.Goto( sEnd );
					m_lbB.Bind( sErr );
					m_lbB.Intrinsic( CLsCode::MX_LI_DIVIDE_ERROR, CLsCode::MX_VARNODE(), std::vector<CLsCode::MX_VARNODE>() );
					m_lbB.Bind( sEnd );
					break;
				}
				default : {
					const CLsCode::MX_VARNODE vBase = m_diI.ui8ExplicitOperands ? Fit( Read( 0 ), 1 ) : K( 10, 1 );
					m_lbB.Op( CLsCode::MX_LO_INT_ADD, vAl, vAl0, Bin( CLsCode::MX_LO_INT_MULT, vAh, vBase ) );
					m_lbB.Copy( vAh, K( 0, 1 ) );
					Szp( vAl );
				}
			}
		}

	}	// namespace


	CLsLifterX86::CLsLifterX86( uint32_t _ui32Architecture ) :
		m_ui32Architecture( _ui32Architecture ) {
		m_vOffsets.assign( CDisasmX86::MX_R_TOTAL, UINT64_MAX );
		uint64_t ui64Off = 0;
		for ( uint32_t I = 0; I < CDisasmX86::MX_R_TOTAL; ++I ) {
			if ( I == CDisasmX86::MX_R_RFLAGS ) { continue; }
			const MX_DIS_REGISTER drReg = CDisasmX86::Register( I );
			if ( !drReg.Valid() || drReg.ui32Parent != I || !drReg.ui16SizeBits ) { continue; }
			const uint32_t ui32Size = (drReg.ui16SizeBits + 7) / 8;
			m_vOffsets[I] = ui64Off;
			CLsCode::MX_REGISTER rReg;
			rReg.wsName = CDisasmX86Formatter::RegisterName( I, MX_DCA_UPPER );
			rReg.ui64Offset = ui64Off;
			rReg.ui32Size = ui32Size;
			rReg.ui32Id = I;
			switch ( drReg.ui8Class ) {
				case MX_DRC_GENERAL : { rReg.ui8Role = CLsCode::MX_RR_GENERAL; break; }
				case MX_DRC_STACK_POINTER : { rReg.ui8Role = CLsCode::MX_RR_STACK_POINTER; break; }
				case MX_DRC_PROGRAM_COUNTER : { rReg.ui8Role = CLsCode::MX_RR_PROGRAM_COUNTER; break; }
				case MX_DRC_SEGMENT : { rReg.ui8Role = CLsCode::MX_RR_SEGMENT; break; }
				case MX_DRC_VECTOR : {}
				case MX_DRC_MMX : {}
				case MX_DRC_FPU : { rReg.ui8Role = CLsCode::MX_RR_VECTOR; break; }
				default : { rReg.ui8Role = CLsCode::MX_RR_SYSTEM; }
			}
			m_vRegisters.push_back( rReg );
			ui64Off += (ui32Size + 7) & ~7U;
		}
		m_ui64FlagBase = ui64Off;
		const wchar_t wcFlags[MX_F_TOTAL][2] = { { L'C', L'F' }, { L'P', L'F' }, { L'A', L'F' }, { L'Z', L'F' }, { L'S', L'F' }, { L'T', L'F' }, { L'I', L'F' }, { L'D', L'F' }, { L'O', L'F' }, { L'A', L'C' }, { L'I', L'D' } };
		for ( uint32_t I = 0; I < MX_F_TOTAL; ++I ) {
			CLsCode::MX_REGISTER rReg;
			rReg.wsName.assign( wcFlags[I], 2 );
			rReg.ui64Offset = m_ui64FlagBase + I;
			rReg.ui32Size = 1;
			rReg.ui8Role = (I == MX_F_TF || I == MX_F_IF || I == MX_F_AC || I == MX_F_ID) ? CLsCode::MX_RR_SYSTEM : (I == MX_F_DF ? CLsCode::MX_RR_GENERAL : CLsCode::MX_RR_FLAG);
			m_vRegisters.push_back( rReg );
		}
		m_ui64FsBase = (m_ui64FlagBase + MX_F_TOTAL + 7) & ~7ULL;
		for ( uint32_t I = 0; I < 2; ++I ) {
			CLsCode::MX_REGISTER rReg;
			const wchar_t wcName[7] = { I ? L'G' : L'F', L'S', L'_', L'B', L'A', L'S', L'E' };
			rReg.wsName.assign( wcName, 7 );
			rReg.ui64Offset = m_ui64FsBase + I * 8;
			rReg.ui32Size = 8;
			rReg.ui8Role = CLsCode::MX_RR_SEGMENT;
			m_vRegisters.push_back( rReg );
		}
		for ( uint32_t I = 0; I < CDisasmX86::MX_R_TOTAL; ++I ) {
			const CLsCode::MX_VARNODE vVar = VarById( I );
			if ( vVar.Valid() ) { m_mNames.emplace( (vVar.ui64Offset << 16) | vVar.ui32Size, I ); }
		}
	}

	/**
	 * Determines whether a called function leaves a register as it was (RBX, RBP, RSI, RDI, and R12 to R15 in the Microsoft conventions,
	 *	and the stack pointer and segment registers).
	 *
	 * \param _rReg The register.
	 * \return Returns true if calls preserve the register.
	 **/
	bool CLsLifterX86::CalleeSaved( const CLsCode::MX_REGISTER &_rReg ) const {
		if ( CLsLifter::CalleeSaved( _rReg ) ) { return true; }
		if ( _rReg.ui8Role != CLsCode::MX_RR_GENERAL || _rReg.ui64Offset >= m_ui64FlagBase ) { return false; }
		switch ( _rReg.ui32Id ) {
			case CDisasmX86::MX_R_RAX + 3 : {}
			case CDisasmX86::MX_R_RAX + 5 : {}
			case CDisasmX86::MX_R_RAX + 6 : {}
			case CDisasmX86::MX_R_RAX + 7 : {}
			case CDisasmX86::MX_R_RAX + 12 : {}
			case CDisasmX86::MX_R_RAX + 13 : {}
			case CDisasmX86::MX_R_RAX + 14 : {}
			case CDisasmX86::MX_R_RAX + 15 : { return true; }
			default : { return false; }
		}
	}

	/**
	 * Gets the name of an intrinsic (the mnemonic it stands for).
	 *
	 * \param _ui32Intrinsic The intrinsic.
	 * \return Returns the name.
	 **/
	std::wstring CLsLifterX86::IntrinsicName( uint32_t _ui32Intrinsic ) const {
		if ( _ui32Intrinsic >= CLsCode::MX_LI_FIRST_SHARED ) { return CLsCode::SharedIntrinsicName( _ui32Intrinsic ); }
		return CDisasmX86Formatter::MnemonicName( _ui32Intrinsic, MX_DCA_LOWER );
	}

	/**
	 * Gets the name of a part of the register space.
	 *
	 * \param _vVar The register varnode.
	 * \return Returns the name.
	 **/
	std::wstring CLsLifterX86::RegisterName( const CLsCode::MX_VARNODE &_vVar ) const {
		auto aIt = m_mNames.find( (_vVar.ui64Offset << 16) | _vVar.ui32Size );
		if ( aIt != m_mNames.end() ) { return CDisasmX86Formatter::RegisterName( aIt->second, MX_DCA_UPPER ); }
		return CLsLifter::RegisterName( _vVar );
	}

	/**
	 * Gets the varnode of a register of the decoder.
	 *
	 * \param _drReg The register.
	 * \return Returns the varnode (invalid if the register has no place in the register space).
	 **/
	CLsCode::MX_VARNODE CLsLifterX86::Var( const MX_DIS_REGISTER &_drReg ) const {
		if ( !_drReg.Valid() || _drReg.ui32Parent >= m_vOffsets.size() || m_vOffsets[_drReg.ui32Parent] == UINT64_MAX || !_drReg.ui16SizeBits ) { return CLsCode::MX_VARNODE(); }
		return CLsCode::Reg( m_vOffsets[_drReg.ui32Parent] + _drReg.ui16OffsetBits / 8, (_drReg.ui16SizeBits + 7) / 8 );
	}

	/**
	 * Gets the varnode of a register of the decoder by ID.
	 *
	 * \param _ui32Id The CDisasmX86::MX_REGISTERS value.
	 * \return Returns the varnode.
	 **/
	CLsCode::MX_VARNODE CLsLifterX86::VarById( uint32_t _ui32Id ) const {
		return Var( CDisasmX86::Register( _ui32Id ) );
	}

	/**
	 * Translates an instruction.
	 *
	 * \param _diInstruction The instruction, decoded at MX_DDL_FULL.
	 * \param _tTranslation Receives the translation.
	 * \return Returns false if the instruction is not valid.
	 **/
	bool CLsLifterX86::Lift( const MX_DIS_INSTRUCTION &_diInstruction, CLsCode::MX_TRANSLATION &_tTranslation ) const {
		using X = CDisasmX86;
		using L = CLsLifterX86;
		CLsBuilder lbB( _tTranslation, _diInstruction.ui64Address, _diInstruction.ui64NextAddress );
		if ( !_diInstruction.ui8Size || !_diInstruction.Valid() ) { return false; }
		CLiftX86 lX( lbB, _diInstruction, (*this) );
		const uint32_t ui32Mn = _diInstruction.ui32Mnemonic;
		auto K = CLiftX86::K;
		auto fNone = [&]() { return std::vector<CLsCode::MX_VARNODE>(); };
		const uint32_t ui32Ssz = lX.m_ui32Ssz;
		const uint32_t ui32S0 = _diInstruction.ui8OperandCount ? lX.Size( 0 ) : ui32Ssz;
		const bool bExplicit2 = _diInstruction.ui8ExplicitOperands >= 2;
		auto fBswap = [&]( const CLsCode::MX_VARNODE &_vV ) {
			CLsCode::MX_VARNODE vRes = lX.Part( _vV, 0, 1 );
			for ( uint32_t I = 1; I < _vV.ui32Size; ++I ) { vRes = lbB.Binary( CLsCode::MX_LO_PIECE, I + 1, vRes, lX.Part( _vV, I, 1 ) ); }
			return vRes;
		};
		if ( ui32Mn >= X::MX_M_JO && ui32Mn <= X::MX_M_JG ) {
			lbB.Op( CLsCode::MX_LO_CBRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lX.Target(), 8 ), lX.Cond( _diInstruction.ui8Condition ) );
		}
		else if ( ui32Mn >= X::MX_M_SETO && ui32Mn <= X::MX_M_SETG ) { lX.Write( 0, lX.Cond( _diInstruction.ui8Condition ) ); }
		else if ( ui32Mn >= X::MX_M_CMOVO && ui32Mn <= X::MX_M_CMOVG ) {
			const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
			const size_t sNo = lbB.Label(), sEnd = lbB.Label();
			lbB.GotoIf( sNo, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.Cond( _diInstruction.ui8Condition ) ) );
			lX.Write( 0, vSrc );
			lbB.Goto( sEnd );
			lbB.Bind( sNo );
			if ( lX.m_b64 && ui32S0 == 4 ) { lX.Write( 0, lX.Read( 0 ) ); }
			lbB.Bind( sEnd );
		}
		else if ( ui32Mn >= X::MX_M_MOVSB && ui32Mn <= X::MX_M_OUTSD ) { lX.String(); }
		else if ( !lX.Sse() ) {
			switch ( ui32Mn ) {
				case X::MX_M_ADD : { lX.AddSub( false, false, true ); break; }
				case X::MX_M_ADC : { lX.AddSub( false, true, true ); break; }
				case X::MX_M_SUB : { lX.AddSub( true, false, true ); break; }
				case X::MX_M_SBB : { lX.AddSub( true, true, true ); break; }
				case X::MX_M_CMP : { lX.AddSub( true, false, false ); break; }
				case X::MX_M_AND : { lX.Logic( CLsCode::MX_LO_INT_AND, true ); break; }
				case X::MX_M_OR : { lX.Logic( CLsCode::MX_LO_INT_OR, true ); break; }
				case X::MX_M_XOR : { lX.Logic( CLsCode::MX_LO_INT_XOR, true ); break; }
				case X::MX_M_TEST : { lX.Logic( CLsCode::MX_LO_INT_AND, false ); break; }
				case X::MX_M_INC : {}
				case X::MX_M_DEC : {
					const CLsCode::MX_VARNODE vA = lX.Keep( lX.Read( 0 ) ), vOne = K( 1, ui32S0 );
					const bool bInc = ui32Mn == X::MX_M_INC;
					const CLsCode::MX_VARNODE vRes = lX.Bin( bInc ? CLsCode::MX_LO_INT_ADD : CLsCode::MX_LO_INT_SUB, vA, vOne );
					lX.SetF( L::MX_F_OF, lX.Test( bInc ? CLsCode::MX_LO_INT_SCARRY : CLsCode::MX_LO_INT_SBORROW, vA, vOne ) );
					lX.Af( vA, vOne, vRes );
					lX.Szp( vRes );
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_NEG : {
					const CLsCode::MX_VARNODE vA = lX.Keep( lX.Read( 0 ) ), vZero = K( 0, ui32S0 );
					const CLsCode::MX_VARNODE vRes = lbB.Unary( CLsCode::MX_LO_INT_NEG, ui32S0, vA );
					lX.SetF( L::MX_F_CF, lX.Test( CLsCode::MX_LO_INT_NOTEQUAL, vA, vZero ) );
					lX.SetF( L::MX_F_OF, lX.Test( CLsCode::MX_LO_INT_SBORROW, vZero, vA ) );
					lX.Af( vZero, vA, vRes );
					lX.Szp( vRes );
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_NOT : { lX.Write( 0, lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, lX.Read( 0 ) ) ); break; }
				case X::MX_M_ROL : {}
				case X::MX_M_ROR : {}
				case X::MX_M_RCL : {}
				case X::MX_M_RCR : {}
				case X::MX_M_SHL : {}
				case X::MX_M_SAL : {}
				case X::MX_M_SHR : {}
				case X::MX_M_SAR : { lX.Shift(); break; }
				case X::MX_M_SHLD : { lX.ShiftDouble( true ); break; }
				case X::MX_M_SHRD : { lX.ShiftDouble( false ); break; }
				case X::MX_M_MUL : {}
				case X::MX_M_IMUL : {}
				case X::MX_M_DIV : {}
				case X::MX_M_IDIV : { lX.MulDiv(); break; }
				case X::MX_M_DAA : {}
				case X::MX_M_DAS : {}
				case X::MX_M_AAA : {}
				case X::MX_M_AAS : {}
				case X::MX_M_AAM : {}
				case X::MX_M_AAD : { lX.Bcd(); break; }
				case X::MX_M_SALC : { lbB.Op( CLsCode::MX_LO_INT_NEG, lX.Gpr( 0, 1 ), lX.F( L::MX_F_CF ) ); break; }
				case X::MX_M_BT : {}
				case X::MX_M_BTS : {}
				case X::MX_M_BTR : {}
				case X::MX_M_BTC : { lX.BitTest(); break; }
				case X::MX_M_BSF : {}
				case X::MX_M_BSR : {
					const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
					const CLsCode::MX_VARNODE vZero = lX.Test( CLsCode::MX_LO_INT_EQUAL, vSrc, K( 0, ui32S0 ) );
					lX.SetF( L::MX_F_ZF, vZero );
					lX.Undefined();
					const size_t sEnd = lbB.Label(), sDone = lbB.Label();
					lbB.GotoIf( sEnd, vZero );
					CLsCode::MX_VARNODE vRes;
					if ( ui32Mn == X::MX_M_BSF ) { vRes = lbB.Unary( CLsCode::MX_LO_POPCOUNT, ui32S0, lX.Bin( CLsCode::MX_LO_INT_SUB, lX.Bin( CLsCode::MX_LO_INT_AND, vSrc, lbB.Unary( CLsCode::MX_LO_INT_NEG, ui32S0, vSrc ) ), K( 1, ui32S0 ) ) ); }
					else { vRes = lX.Bin( CLsCode::MX_LO_INT_SUB, K( ui32S0 * 8 - 1, ui32S0 ), lbB.Unary( CLsCode::MX_LO_LZCOUNT, ui32S0, vSrc ) ); }
					lX.Write( 0, vRes );
					lbB.Goto( sDone );
					lbB.Bind( sEnd );
					if ( lX.m_b64 && ui32S0 == 4 ) { lX.Write( 0, lX.Read( 0 ) ); }
					lbB.Bind( sDone );
					break;
				}
				case X::MX_M_TZCNT : {}
				case X::MX_M_LZCNT : {
					const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
					const CLsCode::MX_VARNODE vRes = ui32Mn == X::MX_M_TZCNT ?
						lbB.Unary( CLsCode::MX_LO_POPCOUNT, ui32S0, lX.Bin( CLsCode::MX_LO_INT_SUB, lX.Bin( CLsCode::MX_LO_INT_AND, vSrc, lbB.Unary( CLsCode::MX_LO_INT_NEG, ui32S0, vSrc ) ), K( 1, ui32S0 ) ) ) :
						lbB.Unary( CLsCode::MX_LO_LZCOUNT, ui32S0, vSrc );
					lX.SetF( L::MX_F_CF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vSrc, K( 0, ui32S0 ) ) );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vRes, K( 0, ui32S0 ) ) );
					lX.Undefined();
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_POPCNT : {
					const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vSrc, K( 0, ui32S0 ) ) );
					for ( uint32_t F : { uint32_t( L::MX_F_CF ), uint32_t( L::MX_F_OF ), uint32_t( L::MX_F_SF ), uint32_t( L::MX_F_AF ), uint32_t( L::MX_F_PF ) } ) { lX.SetF( F, K( 0, 1 ) ); }
					lX.Write( 0, lbB.Unary( CLsCode::MX_LO_POPCOUNT, ui32S0, vSrc ) );
					break;
				}
				case X::MX_M_BSWAP : {
					if ( ui32S0 < 4 ) {
						const CLsCode::MX_VARNODE vT = lbB.Temp( ui32S0 );
						lbB.Intrinsic( CLsCode::MX_LI_UNDEFINED, vT, fNone() );
						lX.Write( 0, vT );
					}
					else { lX.Write( 0, fBswap( lX.Keep( lX.Read( 0 ) ) ) ); }
					break;
				}
				case X::MX_M_MOVBE : { lX.Write( 0, fBswap( lX.Keep( lX.Read( 1, ui32S0 ) ) ) ); break; }
				case X::MX_M_MOV : {}
				case X::MX_M_MOVNTI : {
					const MX_DIS_OPERAND & doSrc = _diInstruction.oOperands[1];
					CLsCode::MX_VARNODE vV = lX.Read( 1 );
					if ( doSrc.ui8Kind == MX_DOK_IMMEDIATE ) { vV = lX.Sext( vV, ui32S0 ); }
					lX.Write( 0, vV );
					break;
				}
				case X::MX_M_MOVZX : { lX.Write( 0, lX.Fit( lX.Read( 1 ), ui32S0 ) ); break; }
				case X::MX_M_MOVSX : {}
				case X::MX_M_MOVSXD : { lX.Write( 0, lX.Sext( lX.Read( 1 ), ui32S0 ) ); break; }
				case X::MX_M_LEA : { lX.Write( 0, lX.Fit( lX.Ea( _diInstruction.oOperands[1], false ), ui32S0 ) ); break; }
				case X::MX_M_XCHG : {
					const CLsCode::MX_VARNODE vA = lX.Keep( lX.Read( 0 ) ), vB = lX.Keep( lX.Read( 1 ) );
					lX.Write( 0, vB );
					lX.Write( 1, vA );
					break;
				}
				case X::MX_M_XADD : {
					const CLsCode::MX_VARNODE vA = lX.Keep( lX.Read( 0 ) ), vB = lX.Keep( lX.Read( 1 ) );
					const CLsCode::MX_VARNODE vRes = lX.Bin( CLsCode::MX_LO_INT_ADD, vA, vB );
					lX.SetF( L::MX_F_CF, lX.Test( CLsCode::MX_LO_INT_CARRY, vA, vB ) );
					lX.SetF( L::MX_F_OF, lX.Test( CLsCode::MX_LO_INT_SCARRY, vA, vB ) );
					lX.Af( vA, vB, vRes );
					lX.Szp( vRes );
					lX.Write( 1, vA );
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_CMPXCHG : {
					const CLsCode::MX_VARNODE vD = lX.Keep( lX.Read( 0 ) ), vSrc = lX.Keep( lX.Read( 1 ) ), vAcc = lX.Keep( lX.Acc( ui32S0 ) );
					const CLsCode::MX_VARNODE vRes = lX.Bin( CLsCode::MX_LO_INT_SUB, vAcc, vD );
					lX.SetF( L::MX_F_CF, lX.Test( CLsCode::MX_LO_INT_LESS, vAcc, vD ) );
					lX.SetF( L::MX_F_OF, lX.Test( CLsCode::MX_LO_INT_SBORROW, vAcc, vD ) );
					lX.Af( vAcc, vD, vRes );
					lX.Szp( vRes );
					const size_t sNe = lbB.Label(), sEnd = lbB.Label();
					lbB.GotoIf( sNe, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.F( L::MX_F_ZF ) ) );
					lX.Write( 0, vSrc );
					lbB.Goto( sEnd );
					lbB.Bind( sNe );
					lX.Write( 0, vD );
					lX.WriteVar( lX.Acc( ui32S0 ), vD );
					lbB.Bind( sEnd );
					break;
				}
				case X::MX_M_CMPXCHG8B : {}
				case X::MX_M_CMPXCHG16B : {
					const uint32_t ui32H = ui32Mn == X::MX_M_CMPXCHG8B ? 4 : 8;
					const CLsCode::MX_VARNODE vAddr = lX.Ea( _diInstruction.oOperands[0] );
					const CLsCode::MX_VARNODE vM = lbB.Load( ui32H * 2, vAddr );
					const CLsCode::MX_VARNODE vCmp = lbB.Binary( CLsCode::MX_LO_PIECE, ui32H * 2, lX.Gpr( 2, ui32H ), lX.Gpr( 0, ui32H ) );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vM, vCmp ) );
					const size_t sNe = lbB.Label(), sEnd = lbB.Label();
					lbB.GotoIf( sNe, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.F( L::MX_F_ZF ) ) );
					lbB.Store( vAddr, lbB.Binary( CLsCode::MX_LO_PIECE, ui32H * 2, lX.Gpr( 1, ui32H ), lX.Gpr( 3, ui32H ) ) );
					lbB.Goto( sEnd );
					lbB.Bind( sNe );
					lX.WriteVar( lX.Gpr( 0, ui32H ), lX.Part( vM, 0, ui32H ) );
					lX.WriteVar( lX.Gpr( 2, ui32H ), lX.Part( vM, ui32H, ui32H ) );
					lbB.Bind( sEnd );
					break;
				}
				case X::MX_M_NOP : {}
				case X::MX_M_PAUSE : {}
				case X::MX_M_ENDBR32 : {}
				case X::MX_M_ENDBR64 : {}
				case X::MX_M_PREFETCH : {}
				case X::MX_M_PREFETCHW : {}
				case X::MX_M_PREFETCHNTA : {}
				case X::MX_M_PREFETCHT0 : {}
				case X::MX_M_PREFETCHT1 : {}
				case X::MX_M_PREFETCHT2 : { break; }
				case X::MX_M_PUSH : {
					const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
					uint32_t ui32Size = ui32S0;
					if ( doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui8Class == MX_DRC_SEGMENT ) { ui32Size = lX.Osz16() ? 2 : (lX.m_b64 ? 8 : 4); }
					CLsCode::MX_VARNODE vV = lX.Read( 0 );
					vV = doOp.ui8Kind == MX_DOK_IMMEDIATE ? lX.Sext( vV, ui32Size ) : lX.Fit( vV, ui32Size );
					lX.Push( vV );
					break;
				}
				case X::MX_M_POP : {
					const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[0];
					uint32_t ui32Size = ui32S0;
					if ( doOp.ui8Kind == MX_DOK_REGISTER && doOp.rRegister.ui8Class == MX_DRC_SEGMENT ) { ui32Size = lX.Osz16() ? 2 : (lX.m_b64 ? 8 : 4); }
					lX.Write( 0, lX.Keep( lX.Pop( ui32Size ) ) );
					break;
				}
				case X::MX_M_PUSHA : {}
				case X::MX_M_PUSHAD : {
					const uint32_t ui32Size = ui32Mn == X::MX_M_PUSHA ? 2 : 4;
					const CLsCode::MX_VARNODE vSp = lX.Keep( lX.Gpr( 4, ui32Size ) );
					for ( uint32_t I = 0; I < 8; ++I ) { lX.Push( I == 4 ? vSp : lX.Gpr( I, ui32Size ) ); }
					break;
				}
				case X::MX_M_POPA : {}
				case X::MX_M_POPAD : {
					const uint32_t ui32Size = ui32Mn == X::MX_M_POPA ? 2 : 4;
					for ( uint32_t I = 8; I--; ) {
						const CLsCode::MX_VARNODE vV = lX.Pop( ui32Size );
						if ( I != 4 ) { lX.WriteVar( lX.Gpr( I, ui32Size ), vV ); }
					}
					break;
				}
				case X::MX_M_PUSHF : {}
				case X::MX_M_PUSHFD : {}
				case X::MX_M_PUSHFQ : {
					lX.Push( lX.FlagsImage( ui32Mn == X::MX_M_PUSHF ? 2 : (ui32Mn == X::MX_M_PUSHFD ? 4 : 8) ) );
					break;
				}
				case X::MX_M_POPF : {}
				case X::MX_M_POPFD : {}
				case X::MX_M_POPFQ : {
					lX.SetFlagsImage( lX.Keep( lX.Pop( ui32Mn == X::MX_M_POPF ? 2 : (ui32Mn == X::MX_M_POPFD ? 4 : 8) ) ), true );
					break;
				}
				case X::MX_M_ENTER : {
					const uint64_t ui64Alloc = _diInstruction.oOperands[0].ui64Value & 0xFFFF;
					const uint32_t ui32Level = bExplicit2 ? uint32_t( _diInstruction.oOperands[1].ui64Value & 0x1F ) : 0;
					const uint32_t ui32Size = lX.Osz16() ? 2 : ui32Ssz;
					const CLsCode::MX_VARNODE vBp = lX.Gpr( 5, ui32Ssz );
					lX.Push( lX.Gpr( 5, ui32Size ) );
					const CLsCode::MX_VARNODE vFrame = lX.Keep( lX.Sp() );
					for ( uint32_t I = 1; I < ui32Level; ++I ) {
						lX.WriteVar( vBp, lX.Bin( CLsCode::MX_LO_INT_SUB, vBp, K( ui32Size, ui32Ssz ) ) );
						lX.Push( lbB.Load( ui32Size, lX.Fit( vBp, 8 ) ) );
					}
					if ( ui32Level ) { lX.Push( lX.Fit( vFrame, ui32Size ) ); }
					lX.WriteVar( vBp, vFrame );
					lX.WriteVar( lX.Sp(), lX.Bin( CLsCode::MX_LO_INT_SUB, lX.Sp(), K( ui64Alloc, ui32Ssz ) ) );
					break;
				}
				case X::MX_M_LEAVE : {
					const uint32_t ui32Size = lX.Osz16() ? 2 : ui32Ssz;
					lX.WriteVar( lX.Sp(), lX.Gpr( 5, ui32Ssz ) );
					lX.WriteVar( lX.Gpr( 5, ui32Size ), lX.Keep( lX.Pop( ui32Size ) ) );
					break;
				}
				case X::MX_M_CBW : { lbB.Copy( lX.Gpr( 0, 2 ), lX.Sext( lX.Gpr( 0, 1 ), 2 ) ); break; }
				case X::MX_M_CWDE : { lX.WriteVar( lX.Gpr( 0, 4 ), lX.Sext( lX.Gpr( 0, 2 ), 4 ) ); break; }
				case X::MX_M_CDQE : { lbB.Copy( lX.Gpr( 0, 8 ), lX.Sext( lX.Gpr( 0, 4 ), 8 ) ); break; }
				case X::MX_M_CWD : { lbB.Copy( lX.Gpr( 2, 2 ), lX.Part( lX.Sext( lX.Gpr( 0, 2 ), 4 ), 2, 2 ) ); break; }
				case X::MX_M_CDQ : { lX.WriteVar( lX.Gpr( 2, 4 ), lX.Part( lX.Sext( lX.Gpr( 0, 4 ), 8 ), 4, 4 ) ); break; }
				case X::MX_M_CQO : { lbB.Copy( lX.Gpr( 2, 8 ), lX.Part( lX.Sext( lX.Gpr( 0, 8 ), 16 ), 8, 8 ) ); break; }
				case X::MX_M_LAHF : { lbB.Copy( CLsCode::Reg( lX.Gpr( 0, 1 ).ui64Offset + 1, 1 ), lX.FlagsImage( 1 ) ); break; }
				case X::MX_M_SAHF : { lX.SetFlagsImage( lX.Keep( CLsCode::Reg( lX.Gpr( 0, 1 ).ui64Offset + 1, 1 ) ), false ); break; }
				case X::MX_M_CLC : { lX.SetF( L::MX_F_CF, K( 0, 1 ) ); break; }
				case X::MX_M_STC : { lX.SetF( L::MX_F_CF, K( 1, 1 ) ); break; }
				case X::MX_M_CMC : { lX.SetF( L::MX_F_CF, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.F( L::MX_F_CF ) ) ); break; }
				case X::MX_M_CLD : { lX.SetF( L::MX_F_DF, K( 0, 1 ) ); break; }
				case X::MX_M_STD : { lX.SetF( L::MX_F_DF, K( 1, 1 ) ); break; }
				case X::MX_M_CLI : { lX.SetF( L::MX_F_IF, K( 0, 1 ) ); break; }
				case X::MX_M_STI : { lX.SetF( L::MX_F_IF, K( 1, 1 ) ); break; }
				case X::MX_M_JCXZ : {}
				case X::MX_M_JECXZ : {}
				case X::MX_M_JRCXZ : {
					const uint32_t ui32C = ui32Mn == X::MX_M_JCXZ ? 2 : (ui32Mn == X::MX_M_JECXZ ? 4 : 8);
					lbB.Op( CLsCode::MX_LO_CBRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lX.Target(), 8 ), lX.Test( CLsCode::MX_LO_INT_EQUAL, lX.Gpr( 1, ui32C ), K( 0, ui32C ) ) );
					break;
				}
				case X::MX_M_LOOP : {}
				case X::MX_M_LOOPE : {}
				case X::MX_M_LOOPNE : {
					const uint32_t ui32C = lX.m_ui32Asz;
					const CLsCode::MX_VARNODE vCx = lX.Gpr( 1, ui32C );
					lX.WriteVar( vCx, lX.Bin( CLsCode::MX_LO_INT_SUB, vCx, K( 1, ui32C ) ) );
					CLsCode::MX_VARNODE vCond = lX.Test( CLsCode::MX_LO_INT_NOTEQUAL, vCx, K( 0, ui32C ) );
					if ( ui32Mn == X::MX_M_LOOPE ) { vCond = lX.Test( CLsCode::MX_LO_BOOL_AND, vCond, lX.F( L::MX_F_ZF ) ); }
					else if ( ui32Mn == X::MX_M_LOOPNE ) { vCond = lX.Test( CLsCode::MX_LO_BOOL_AND, vCond, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.F( L::MX_F_ZF ) ) ); }
					lbB.Op( CLsCode::MX_LO_CBRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lX.Target(), 8 ), vCond );
					break;
				}
				case X::MX_M_JMP : {
					if ( _diInstruction.oOperands[0].ui8Kind == MX_DOK_ADDRESS ) { lbB.Op( CLsCode::MX_LO_BRANCH, CLsCode::MX_VARNODE(), CLsCode::Ram( lX.Target(), 8 ) ); }
					else { lbB.Op( CLsCode::MX_LO_BRANCHIND, CLsCode::MX_VARNODE(), lX.Fit( lX.Read( 0 ), 8 ) ); }
					break;
				}
				case X::MX_M_CALL : {
					const uint32_t ui32Size = lX.Osz16() && !lX.m_b64 ? 2 : ui32Ssz;
					if ( _diInstruction.oOperands[0].ui8Kind == MX_DOK_ADDRESS ) {
						lX.Push( K( _diInstruction.ui64NextAddress, ui32Size ) );
						lbB.Op( CLsCode::MX_LO_CALL, CLsCode::MX_VARNODE(), CLsCode::Ram( lX.Target(), 8 ) );
					}
					else {
						const CLsCode::MX_VARNODE vT = lX.Keep( lX.Fit( lX.Read( 0 ), 8 ) );
						lX.Push( K( _diInstruction.ui64NextAddress, ui32Size ) );
						lbB.Op( CLsCode::MX_LO_CALLIND, CLsCode::MX_VARNODE(), vT );
					}
					break;
				}
				case X::MX_M_RET : {
					const uint32_t ui32Size = lX.Osz16() && !lX.m_b64 ? 2 : ui32Ssz;
					const CLsCode::MX_VARNODE vT = lX.Keep( lX.Pop( ui32Size ) );
					if ( _diInstruction.ui8ExplicitOperands && _diInstruction.oOperands[0].ui8Kind == MX_DOK_IMMEDIATE ) {
						lX.WriteVar( lX.Sp(), lX.Bin( CLsCode::MX_LO_INT_ADD, lX.Sp(), K( _diInstruction.oOperands[0].ui64Value & 0xFFFF, ui32Ssz ) ) );
					}
					lbB.Op( CLsCode::MX_LO_RETURN, CLsCode::MX_VARNODE(), lX.Fit( vT, 8 ) );
					break;
				}
				case X::MX_M_IN : { lX.Write( 0, lbB.Load( ui32S0, lX.Fit( lX.Read( 1 ), 8 ), CLsCode::MX_LS_IO ) ); break; }
				case X::MX_M_OUT : { lbB.Store( lX.Fit( lX.Read( 0 ), 8 ), lX.Read( 1 ), CLsCode::MX_LS_IO ); break; }
				case X::MX_M_XLAT : {
					const CLsCode::MX_VARNODE vAl = lX.Gpr( 0, 1 );
					CLsCode::MX_VARNODE vAddr = lX.Fit( lX.Bin( CLsCode::MX_LO_INT_ADD, lX.Gpr( 3, lX.m_ui32Asz ), lX.Fit( vAl, lX.m_ui32Asz ) ), 8 );
					for ( size_t I = 0; I < _diInstruction.ui8OperandCount; ++I ) {
						const MX_DIS_OPERAND & doOp = _diInstruction.oOperands[I];
						if ( doOp.ui8Kind == MX_DOK_MEMORY && (doOp.mMemory.rSegment.ui32Id == X::MX_R_FS || doOp.mMemory.rSegment.ui32Id == X::MX_R_GS) ) {
							vAddr = lX.Bin( CLsCode::MX_LO_INT_ADD, vAddr, SegmentBase( doOp.mMemory.rSegment.ui32Id == X::MX_R_GS ) );
						}
					}
					lbB.Copy( vAl, lbB.Load( 1, vAddr ) );
					break;
				}
				case X::MX_M_HLT : { lbB.Intrinsic( CLsCode::MX_LI_HALT, CLsCode::MX_VARNODE(), fNone() ); break; }
				case X::MX_M_INT : {}
				case X::MX_M_INT3 : {}
				case X::MX_M_INT1 : {
					const uint64_t ui64N = ui32Mn == X::MX_M_INT3 ? 3 : (ui32Mn == X::MX_M_INT1 ? 1 : (_diInstruction.oOperands[0].ui64Value & 0xFF));
					lbB.Intrinsic( CLsCode::MX_LI_INTERRUPT, CLsCode::MX_VARNODE(), { K( ui64N, 1 ) } );
					break;
				}
				case X::MX_M_INTO : {
					const size_t sEnd = lbB.Label();
					lbB.GotoIf( sEnd, lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, lX.F( L::MX_F_OF ) ) );
					lbB.Intrinsic( CLsCode::MX_LI_INTERRUPT, CLsCode::MX_VARNODE(), { K( 4, 1 ) } );
					lbB.Bind( sEnd );
					break;
				}
				case X::MX_M_UD0 : {}
				case X::MX_M_UD1 : {}
				case X::MX_M_UD2 : { lbB.Intrinsic( CLsCode::MX_LI_TRAP, CLsCode::MX_VARNODE(), fNone() ); break; }
				case X::MX_M_ANDN : {
					const CLsCode::MX_VARNODE vRes = lX.Bin( CLsCode::MX_LO_INT_AND, lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, lX.Read( 1 ) ), lX.Read( 2 ) );
					lX.SignF( L::MX_F_SF, vRes );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vRes, K( 0, ui32S0 ) ) );
					lX.SetF( L::MX_F_CF, K( 0, 1 ) );
					lX.SetF( L::MX_F_OF, K( 0, 1 ) );
					lX.Undefined();
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_BEXTR : {
					const CLsCode::MX_VARNODE vCtl = lX.Keep( lX.Read( 2 ) );
					const CLsCode::MX_VARNODE vSh = lX.Bin( CLsCode::MX_LO_INT_RIGHT, lX.Read( 1 ), lX.Fit( lX.Part( vCtl, 0, 1 ), ui32S0 ) );
					const CLsCode::MX_VARNODE vMask = lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, lX.Bin( CLsCode::MX_LO_INT_LEFT, lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, K( 0, ui32S0 ) ), lX.Fit( lX.Part( vCtl, 1, 1 ), ui32S0 ) ) );
					const CLsCode::MX_VARNODE vRes = lX.Bin( CLsCode::MX_LO_INT_AND, vSh, vMask );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vRes, K( 0, ui32S0 ) ) );
					lX.SetF( L::MX_F_CF, K( 0, 1 ) );
					lX.SetF( L::MX_F_OF, K( 0, 1 ) );
					lX.Undefined();
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_BLSI : {}
				case X::MX_M_BLSMSK : {}
				case X::MX_M_BLSR : {
					const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
					const CLsCode::MX_VARNODE vM1 = lX.Bin( CLsCode::MX_LO_INT_SUB, vSrc, K( 1, ui32S0 ) );
					CLsCode::MX_VARNODE vRes;
					if ( ui32Mn == X::MX_M_BLSI ) { vRes = lX.Bin( CLsCode::MX_LO_INT_AND, lbB.Unary( CLsCode::MX_LO_INT_NEG, ui32S0, vSrc ), vSrc ); }
					else if ( ui32Mn == X::MX_M_BLSMSK ) { vRes = lX.Bin( CLsCode::MX_LO_INT_XOR, vM1, vSrc ); }
					else { vRes = lX.Bin( CLsCode::MX_LO_INT_AND, vM1, vSrc ); }
					const CLsCode::MX_VARNODE vZero = lX.Test( CLsCode::MX_LO_INT_EQUAL, vSrc, K( 0, ui32S0 ) );
					lX.SetF( L::MX_F_CF, ui32Mn == X::MX_M_BLSI ? lbB.Unary( CLsCode::MX_LO_BOOL_NOT, 1, vZero ) : vZero );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vRes, K( 0, ui32S0 ) ) );
					lX.SignF( L::MX_F_SF, vRes );
					lX.SetF( L::MX_F_OF, K( 0, 1 ) );
					lX.Undefined();
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_BZHI : {
					const CLsCode::MX_VARNODE vN = lX.Keep( lX.Fit( lX.Read( 2 ), 1 ) );
					const CLsCode::MX_VARNODE vMask = lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, lX.Bin( CLsCode::MX_LO_INT_LEFT, lbB.Unary( CLsCode::MX_LO_INT_NOT, ui32S0, K( 0, ui32S0 ) ), lX.Fit( vN, ui32S0 ) ) );
					const CLsCode::MX_VARNODE vRes = lX.Bin( CLsCode::MX_LO_INT_AND, lX.Read( 1 ), vMask );
					lX.SetF( L::MX_F_CF, lX.Test( CLsCode::MX_LO_INT_LESS, K( ui32S0 * 8 - 1, 1 ), vN ) );
					lX.SetF( L::MX_F_ZF, lX.Test( CLsCode::MX_LO_INT_EQUAL, vRes, K( 0, ui32S0 ) ) );
					lX.SignF( L::MX_F_SF, vRes );
					lX.SetF( L::MX_F_OF, K( 0, 1 ) );
					lX.Undefined();
					lX.Write( 0, vRes );
					break;
				}
				case X::MX_M_MULX : {
					const CLsCode::MX_VARNODE vFull = lbB.Binary( CLsCode::MX_LO_INT_MULT, ui32S0 * 2, lX.Fit( lX.Gpr( 2, ui32S0 ), ui32S0 * 2 ), lX.Fit( lX.Read( 2 ), ui32S0 * 2 ) );
					lX.Write( 1, lX.Fit( vFull, ui32S0 ) );
					lX.Write( 0, lX.Part( vFull, ui32S0, ui32S0 ) );
					break;
				}
				case X::MX_M_RORX : {
					const uint64_t ui64R = _diInstruction.oOperands[2].ui64Value & (ui32S0 * 8 - 1);
					const CLsCode::MX_VARNODE vSrc = lX.Keep( lX.Read( 1 ) );
					lX.Write( 0, lX.Bin( CLsCode::MX_LO_INT_OR, lX.Bin( CLsCode::MX_LO_INT_RIGHT, vSrc, K( ui64R, ui32S0 ) ), lX.Bin( CLsCode::MX_LO_INT_LEFT, vSrc, K( ui32S0 * 8 - ui64R, ui32S0 ) ) ) );
					break;
				}
				case X::MX_M_SARX : {}
				case X::MX_M_SHLX : {}
				case X::MX_M_SHRX : {
					const CLsCode::MX_VARNODE vC = lX.Bin( CLsCode::MX_LO_INT_AND, lX.Fit( lX.Read( 2 ), ui32S0 ), K( ui32S0 * 8 - 1, ui32S0 ) );
					const uint8_t ui8Op = ui32Mn == X::MX_M_SARX ? CLsCode::MX_LO_INT_SRIGHT : (ui32Mn == X::MX_M_SHLX ? CLsCode::MX_LO_INT_LEFT : CLsCode::MX_LO_INT_RIGHT);
					lX.Write( 0, lX.Bin( ui8Op, lX.Read( 1 ), vC ) );
					break;
				}
				case X::MX_M_ADCX : {}
				case X::MX_M_ADOX : {
					const uint32_t ui32F = ui32Mn == X::MX_M_ADCX ? L::MX_F_CF : L::MX_F_OF;
					const CLsCode::MX_VARNODE vA = lX.Keep( lX.Read( 0 ) ), vB = lX.Keep( lX.Read( 1 ) );
					const CLsCode::MX_VARNODE vC = lX.Fit( lX.F( ui32F ), ui32S0 );
					const CLsCode::MX_VARNODE vT = lX.Bin( CLsCode::MX_LO_INT_ADD, vA, vB );
					lX.SetF( ui32F, lX.Test( CLsCode::MX_LO_BOOL_OR, lX.Test( CLsCode::MX_LO_INT_CARRY, vA, vB ), lX.Test( CLsCode::MX_LO_INT_CARRY, vT, vC ) ) );
					lX.Write( 0, lX.Bin( CLsCode::MX_LO_INT_ADD, vT, vC ) );
					break;
				}
				default : { lX.Generic(); }
			}
		}
		lX.Undefined();
		lbB.Finish();
		return true;
	}

}	// namespace mx
