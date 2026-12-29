#include "MXDisasmDataFlow.h"
#include "MXLsCodeValue.h"

#include <algorithm>
#include <deque>
#include <unordered_map>


namespace mx {

	namespace {

		/** A stack slot, a memory cell, or a temporary. */
		struct MX_SLOT {
			int64_t															i64Offset = 0;											/**< The offset from the stack pointer at the entry, the address, or the offset of the temporary. */
			uint32_t														ui32Size = 0;											/**< The size, in bytes. */
			CDisasmDataFlow::MX_VALUE										vValue;													/**< The value. */


			// == Operators.
			/**
			 * Compares slots.
			 *
			 * \param _sOther The other slot.
			 * \return Returns true if the slots are the same.
			 **/
			bool															operator == ( const MX_SLOT &_sOther ) const { return i64Offset == _sOther.i64Offset && ui32Size == _sOther.ui32Size && vValue == _sOther.vValue; }
		};

		/** The state of a path. */
		struct MX_STATE {
			std::vector<CDisasmDataFlow::MX_VALUE>							vRegs;													/**< The registers, by index in CLsLifter::Registers(). */
			std::vector<MX_SLOT>											vSlots;													/**< Stack slots, sorted by offset. */
			std::vector<MX_SLOT>											vMem;													/**< Memory cells at known addresses, sorted by address. */
			std::vector<MX_SLOT>											vTemps;													/**< The temporaries of the instruction. */
			CDisasmDataFlow::MX_BANK										bBank;													/**< The mapper. */
			int64_t															i64PushBase = 0;										/**< The stack height arguments are pushed from. */
			bool															bPushBase = true;										/**< True if i64PushBase is known. */
			bool															bPushed = false;										/**< True if the instruction stored at the top of the stack. */
			bool															bValid = false;											/**< True if the state was reached. */
		};

		/**
		 * Gets the mask of a size.
		 *
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the mask.
		 **/
		uint64_t															Mask( uint32_t _ui32Size ) { return _ui32Size >= 8 ? ~0ULL : ((1ULL << (_ui32Size * 8)) - 1); }

		/**
		 * Sign-extends a value.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the value sign-extended to 64 bits.
		 **/
		int64_t																SignExtend( uint64_t _ui64Value, uint32_t _ui32Size ) {
			if ( _ui32Size >= 8 || !_ui32Size ) { return int64_t( _ui64Value ); }
			const uint64_t ui64Sign = 1ULL << (_ui32Size * 8 - 1);
			const uint64_t ui64V = _ui64Value & Mask( _ui32Size );
			return int64_t( (ui64V ^ ui64Sign) - ui64Sign );
		}

		/**
		 * Makes a constant.
		 *
		 * \param _ui64Value The value.
		 * \param _ui32Size The size, in bytes.
		 * \return Returns the value.
		 **/
		CDisasmDataFlow::MX_VALUE											Constant( uint64_t _ui64Value, uint32_t _ui32Size ) {
			CDisasmDataFlow::MX_VALUE vRet;
			vRet.ui8Kind = CDisasmDataFlow::MX_VK_CONSTANT;
			vRet.ui64Value = _ui64Value & Mask( _ui32Size );
			vRet.ui8Bytes = uint8_t( std::min<uint32_t>( std::max<uint32_t>( _ui32Size, 1 ), 8 ) );
			return vRet;
		}

		/**
		 * Makes a stack-relative value.
		 *
		 * \param _i64Offset The offset from the stack pointer at the entry.
		 * \return Returns the value.
		 **/
		CDisasmDataFlow::MX_VALUE											Stack( int64_t _i64Offset ) {
			CDisasmDataFlow::MX_VALUE vRet;
			vRet.ui8Kind = CDisasmDataFlow::MX_VK_STACK;
			vRet.ui64Value = uint64_t( _i64Offset );
			return vRet;
		}

		/**
		 * Meets two lists of slots (keeps the slots that are the same in both).
		 *
		 * \param _vInto The list to change.
		 * \param _vFrom The other list.
		 * \return Returns true if _vInto changed.
		 **/
		bool																MeetSlots( std::vector<MX_SLOT> &_vInto, const std::vector<MX_SLOT> &_vFrom ) {
			const size_t sBefore = _vInto.size();
			_vInto.erase( std::remove_if( _vInto.begin(), _vInto.end(), [&]( const MX_SLOT &_sSlot ) {
				return std::find( _vFrom.begin(), _vFrom.end(), _sSlot ) == _vFrom.end();
			} ), _vInto.end() );
			return _vInto.size() != sBefore;
		}

		/**
		 * Meets two states.
		 *
		 * \param _sInto The state to change.
		 * \param _sFrom The other state.
		 * \return Returns true if _sInto changed.
		 **/
		bool																Meet( MX_STATE &_sInto, const MX_STATE &_sFrom ) {
			if ( !_sFrom.bValid ) { return false; }
			if ( !_sInto.bValid ) {
				_sInto = _sFrom;
				return true;
			}
			bool bChanged = false;
			for ( size_t I = 0; I < _sInto.vRegs.size() && I < _sFrom.vRegs.size(); ++I ) {
				if ( _sInto.vRegs[I].ui8Kind != CDisasmDataFlow::MX_VK_UNKNOWN && _sInto.vRegs[I] != _sFrom.vRegs[I] ) {
					_sInto.vRegs[I] = CDisasmDataFlow::MX_VALUE();
					bChanged = true;
				}
			}
			bChanged = MeetSlots( _sInto.vSlots, _sFrom.vSlots ) || bChanged;
			bChanged = MeetSlots( _sInto.vMem, _sFrom.vMem ) || bChanged;
			if ( _sInto.bBank.bKnown && !(_sInto.bBank == _sFrom.bBank) ) {
				_sInto.bBank = CDisasmDataFlow::MX_BANK();
				bChanged = true;
			}
			if ( _sInto.bPushBase && (!_sFrom.bPushBase || _sInto.i64PushBase != _sFrom.i64PushBase) ) {
				_sInto.bPushBase = false;
				bChanged = true;
			}
			if ( _sFrom.bPushed && !_sInto.bPushed ) {
				_sInto.bPushed = true;
				bChanged = true;
			}
			return bChanged;
		}

		/**
		 * Class CRunner
		 * \brief Runs one function.
		 **/
		class CRunner {
		public :
			CRunner( const CLsLifter &_llLifter, const CDisasmDataFlow::CContext &_cContext ) :
				m_llLifter( _llLifter ),
				m_cContext( _cContext ) {
				const auto & vRegs = m_llLifter.Registers();
				for ( size_t I = 0; I < vRegs.size(); ++I ) {
					if ( vRegs[I].ui8Role == CLsCode::MX_RR_STACK_POINTER && m_sSp == SIZE_MAX ) { m_sSp = I; }
				}
			}


			// == Functions.
			/**
			 * Runs the function.
			 *
			 * \param _ui64Entry The entry.
			 * \param _bEntryBank The mapper at the entry.
			 * \param _rResult Receives the results.
			 * \return Returns false if there is no stack pointer.
			 **/
			bool															Run( uint64_t _ui64Entry, const CDisasmDataFlow::MX_BANK &_bEntryBank, CDisasmDataFlow::MX_RESULT &_rResult ) {
				_rResult = CDisasmDataFlow::MX_RESULT();
				if ( m_sSp == SIZE_MAX ) { return false; }
				MX_STATE sEntry;
				sEntry.vRegs.assign( m_llLifter.Registers().size(), CDisasmDataFlow::MX_VALUE() );
				sEntry.vRegs[m_sSp] = Stack( 0 );
				sEntry.bBank = _bEntryBank;
				sEntry.bValid = true;
				std::unordered_map<uint64_t, size_t> mIndex;
				std::vector<MX_STATE> vIn;
				std::vector<uint64_t> vAddr;
				std::vector<uint32_t> vRuns;
				std::deque<size_t> dWork;
				auto fNode = [&]( uint64_t _ui64Address ) -> size_t {
					auto aIt = mIndex.find( _ui64Address );
					if ( aIt != mIndex.end() ) { return aIt->second; }
					if ( vAddr.size() >= CDisasmDataFlow::MX_L_INSTRUCTIONS ) { return SIZE_MAX; }
					const size_t sIdx = vAddr.size();
					mIndex.emplace( _ui64Address, sIdx );
					vAddr.push_back( _ui64Address );
					vIn.emplace_back();
					vRuns.push_back( 0 );
					m_vSteps.emplace_back();
					m_vSteps.back().ui64Address = _ui64Address;
					return sIdx;
				};
				const size_t sFirst = fNode( _ui64Entry );
				vIn[sFirst] = sEntry;
				dWork.push_back( sFirst );
				bool bComplete = true;
				std::vector<std::pair<uint64_t, MX_STATE>> vOut;
				while ( !dWork.empty() ) {
					const size_t sNode = dWork.front();
					dWork.pop_front();
					if ( ++vRuns[sNode] > CDisasmDataFlow::MX_L_PASSES ) {
						bComplete = false;
						continue;
					}
					vOut.clear();
					Execute( vAddr[sNode], vIn[sNode], m_vSteps[sNode], vOut );
					for ( auto & pEdge : vOut ) {
						if ( !m_cContext.Member( pEdge.first ) ) { continue; }
						const size_t sTo = fNode( pEdge.first );
						if ( sTo == SIZE_MAX ) {
							bComplete = false;
							continue;
						}
						if ( Meet( vIn[sTo], pEdge.second ) ) { dWork.push_back( sTo ); }
					}
				}
				for ( size_t I = 0; I < vAddr.size(); ++I ) {
					CDisasmDataFlow::MX_STEP & sStep = m_vSteps[I];
					const MX_STATE & sIn = vIn[I];
					if ( !sIn.bValid ) { continue; }
					sStep.bBankBefore = sIn.bBank;
					if ( sIn.vRegs[m_sSp].ui8Kind == CDisasmDataFlow::MX_VK_STACK ) {
						sStep.bStack = true;
						sStep.i64Stack = int64_t( sIn.vRegs[m_sSp].ui64Value );
						m_i64Lowest = std::min( m_i64Lowest, sStep.i64Stack );
					}
					const auto & vRegs = m_llLifter.Registers();
					for ( size_t R = 0; R < vRegs.size() && R < sIn.vRegs.size(); ++R ) {
						if ( vRegs[R].ui8Role != CLsCode::MX_RR_GENERAL || vRegs[R].ui32Id == CLsCode::MX_LS_NO_ID || vRegs[R].ui32Size > 8 ) { continue; }
						if ( sIn.vRegs[R].ui8Kind != CDisasmDataFlow::MX_VK_CONSTANT ) { continue; }
						CDisasmDataFlow::MX_KNOWN kKnown;
						kKnown.ui32Register = uint32_t( R );
						kKnown.ui64Value = sIn.vRegs[R].ui64Value;
						kKnown.ui8Bytes = std::min<uint8_t>( sIn.vRegs[R].ui8Bytes, uint8_t( vRegs[R].ui32Size ) );
						sStep.vKnown.push_back( kKnown );
					}
					_rResult.vSteps.push_back( sStep );
				}
				std::sort( _rResult.vSteps.begin(), _rResult.vSteps.end(), []( const CDisasmDataFlow::MX_STEP &_sL, const CDisasmDataFlow::MX_STEP &_sR ) { return _sL.ui64Address < _sR.ui64Address; } );
				_rResult.i64Lowest = m_i64Lowest;
				_rResult.bReturns = m_bReturns;
				_rResult.bBalanced = m_bBalanced;
				_rResult.bComplete = bComplete;
				const int64_t i64Ret = int64_t( m_llLifter.ReturnAddressBytes() );
				_rResult.ui32Purge = (m_bReturns && m_bBalanced && m_bRetKnown && m_i64Return > i64Ret) ? uint32_t( m_i64Return - i64Ret ) : 0;
				return true;
			}


		protected :
			// == Members.
			/** The lifter. */
			const CLsLifter &												m_llLifter;
			/** The context. */
			const CDisasmDataFlow::CContext &								m_cContext;
			/** The index of the stack pointer. */
			size_t															m_sSp = SIZE_MAX;
			/** The steps, by node. */
			std::vector<CDisasmDataFlow::MX_STEP>							m_vSteps;
			/** The lowest stack height. */
			int64_t															m_i64Lowest = 0;
			/** The stack height at the returns. */
			int64_t															m_i64Return = 0;
			/** True if a return was reached. */
			bool															m_bReturns = false;
			/** True if m_i64Return is known. */
			bool															m_bRetKnown = false;
			/** True if every return has the same known stack height. */
			bool															m_bBalanced = true;


			// == Functions.
			/**
			 * Finds a slot.
			 *
			 * \param _vSlots The slots.
			 * \param _i64Offset The offset or address.
			 * \param _ui32Size The size.
			 * \return Returns the slot, or nullptr.
			 **/
			static const MX_SLOT *											FindSlot( const std::vector<MX_SLOT> &_vSlots, int64_t _i64Offset, uint32_t _ui32Size ) {
				for ( const auto & sSlot : _vSlots ) {
					if ( sSlot.i64Offset == _i64Offset && sSlot.ui32Size == _ui32Size ) { return &sSlot; }
				}
				return nullptr;
			}

			/**
			 * Sets a slot, removing the slots it overlaps.
			 *
			 * \param _vSlots The slots.
			 * \param _i64Offset The offset or address.
			 * \param _ui32Size The size.
			 * \param _vValue The value (unknown values are not kept).
			 **/
			static void														SetSlot( std::vector<MX_SLOT> &_vSlots, int64_t _i64Offset, uint32_t _ui32Size, const CDisasmDataFlow::MX_VALUE &_vValue ) {
				_vSlots.erase( std::remove_if( _vSlots.begin(), _vSlots.end(), [&]( const MX_SLOT &_sSlot ) {
					return _sSlot.i64Offset < _i64Offset + int64_t( _ui32Size ) && _i64Offset < _sSlot.i64Offset + int64_t( _sSlot.ui32Size );
				} ), _vSlots.end() );
				if ( _vValue.ui8Kind == CDisasmDataFlow::MX_VK_UNKNOWN || _vSlots.size() >= CDisasmDataFlow::MX_L_SLOTS ) { return; }
				MX_SLOT sSlot;
				sSlot.i64Offset = _i64Offset;
				sSlot.ui32Size = _ui32Size;
				sSlot.vValue = _vValue;
				_vSlots.push_back( sSlot );
			}

			/**
			 * Reads memory at a known address.
			 *
			 * \param _sState The state.
			 * \param _ui64Address The address.
			 * \param _ui32Size The size.
			 * \return Returns the value.
			 **/
			CDisasmDataFlow::MX_VALUE										LoadAbsolute( const MX_STATE &_sState, uint64_t _ui64Address, uint32_t _ui32Size ) const {
				const MX_SLOT * psSlot = FindSlot( _sState.vMem, int64_t( _ui64Address ), _ui32Size );
				if ( psSlot ) { return psSlot->vValue; }
				uint64_t ui64Value = 0;
				if ( _ui32Size <= 8 && m_cContext.ReadConstant( _ui64Address, _ui32Size, _sState.bBank, ui64Value ) ) { return Constant( ui64Value, _ui32Size ); }
				return CDisasmDataFlow::MX_VALUE();
			}

			/**
			 * Writes memory at a known address.
			 *
			 * \param _sState The state.
			 * \param _ui64Address The address.
			 * \param _ui32Size The size.
			 * \param _vValue The value.
			 * \param _sStep The step (marked if a mapper register is written).
			 **/
			void															StoreAbsolute( MX_STATE &_sState, uint64_t _ui64Address, uint32_t _ui32Size, const CDisasmDataFlow::MX_VALUE &_vValue, CDisasmDataFlow::MX_STEP &_sStep ) const {
				CDisasmDataFlow::MX_VALUE vMasked = _vValue;
				if ( vMasked.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { vMasked.ui64Value &= Mask( _ui32Size ); }
				if ( m_cContext.MapperWrite( _ui64Address, vMasked, _sState.bBank ) ) {
					_sStep.bMapper = true;
					return;
				}
				SetSlot( _sState.vMem, int64_t( _ui64Address ), _ui32Size, vMasked );
			}

			/**
			 * Reads a varnode.
			 *
			 * \param _sState The state.
			 * \param _vVar The varnode.
			 * \return Returns the value.
			 **/
			CDisasmDataFlow::MX_VALUE										Read( const MX_STATE &_sState, const CLsCode::MX_VARNODE &_vVar ) const {
				switch ( _vVar.ui8Space ) {
					case CLsCode::MX_LS_CONSTANT : { return Constant( _vVar.ui64Offset, _vVar.ui32Size ); }
					case CLsCode::MX_LS_REGISTER : {
						const size_t sIdx = m_llLifter.ParentOf( _vVar );
						if ( sIdx == SIZE_MAX || sIdx >= _sState.vRegs.size() ) { return CDisasmDataFlow::MX_VALUE(); }
						const CLsCode::MX_REGISTER & rReg = m_llLifter.Registers()[sIdx];
						if ( rReg.ui32Size > 8 || _vVar.ui32Size > 8 ) { return CDisasmDataFlow::MX_VALUE(); }
						const uint64_t ui64Rel = _vVar.ui64Offset - rReg.ui64Offset;
						const CDisasmDataFlow::MX_VALUE & vParent = _sState.vRegs[sIdx];
						if ( vParent.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) {
							if ( ui64Rel + _vVar.ui32Size > vParent.ui8Bytes ) { return CDisasmDataFlow::MX_VALUE(); }
							return Constant( vParent.ui64Value >> (ui64Rel * 8), _vVar.ui32Size );
						}
						if ( vParent.ui8Kind == CDisasmDataFlow::MX_VK_STACK && ui64Rel == 0 ) { return vParent; }
						return CDisasmDataFlow::MX_VALUE();
					}
					case CLsCode::MX_LS_TEMP : {
						const MX_SLOT * psSlot = FindSlot( _sState.vTemps, int64_t( _vVar.ui64Offset ), _vVar.ui32Size );
						return psSlot ? psSlot->vValue : CDisasmDataFlow::MX_VALUE();
					}
					case CLsCode::MX_LS_MEMORY : { return LoadAbsolute( _sState, _vVar.ui64Offset, _vVar.ui32Size ); }
					default : { return CDisasmDataFlow::MX_VALUE(); }
				}
			}

			/**
			 * Writes a varnode.
			 *
			 * \param _sState The state.
			 * \param _vVar The varnode.
			 * \param _vValue The value.
			 * \param _sStep The step.
			 **/
			void															Write( MX_STATE &_sState, const CLsCode::MX_VARNODE &_vVar, const CDisasmDataFlow::MX_VALUE &_vValue, CDisasmDataFlow::MX_STEP &_sStep ) const {
				switch ( _vVar.ui8Space ) {
					case CLsCode::MX_LS_REGISTER : {
						const size_t sIdx = m_llLifter.ParentOf( _vVar );
						if ( sIdx == SIZE_MAX || sIdx >= _sState.vRegs.size() ) { return; }
						const CLsCode::MX_REGISTER & rReg = m_llLifter.Registers()[sIdx];
						if ( rReg.ui32Size > 8 ) { return; }
						const uint64_t ui64Rel = _vVar.ui64Offset - rReg.ui64Offset;
						CDisasmDataFlow::MX_VALUE & vParent = _sState.vRegs[sIdx];
						if ( sIdx == m_sSp && _vValue.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && ui64Rel == 0 ) {
							vParent = Stack( 0 );
							_sState.vSlots.clear();
							_sState.i64PushBase = 0;
							_sState.bPushBase = true;
							return;
						}
						if ( ui64Rel == 0 && _vVar.ui32Size >= rReg.ui32Size ) {
							vParent = _vValue;
							if ( vParent.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) {
								vParent.ui64Value &= Mask( rReg.ui32Size );
								vParent.ui8Bytes = uint8_t( std::min<uint32_t>( vParent.ui8Bytes, rReg.ui32Size ) );
							}
						}
						else if ( _vValue.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && _vVar.ui32Size < 8 && _vValue.ui8Bytes >= _vVar.ui32Size &&
							((vParent.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && ui64Rel <= vParent.ui8Bytes) || ui64Rel == 0) ) {
							const uint64_t ui64Field = Mask( _vVar.ui32Size ) << (ui64Rel * 8);
							const uint64_t ui64Old = vParent.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ? vParent.ui64Value : 0;
							const uint8_t ui8OldBytes = vParent.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ? vParent.ui8Bytes : uint8_t( 0 );
							vParent.ui8Kind = CDisasmDataFlow::MX_VK_CONSTANT;
							vParent.ui64Value = ((ui64Old & ~ui64Field) | ((_vValue.ui64Value << (ui64Rel * 8)) & ui64Field)) & Mask( rReg.ui32Size );
							vParent.ui8Bytes = uint8_t( std::min<uint64_t>( std::max<uint64_t>( ui8OldBytes, ui64Rel + _vVar.ui32Size ), rReg.ui32Size ) );
						}
						else if ( _vValue.ui8Kind == CDisasmDataFlow::MX_VK_STACK && ui64Rel == 0 ) { vParent = _vValue; }
						else { vParent = CDisasmDataFlow::MX_VALUE(); }
						return;
					}
					case CLsCode::MX_LS_TEMP : {
						SetSlot( _sState.vTemps, int64_t( _vVar.ui64Offset ), _vVar.ui32Size, _vValue );
						return;
					}
					case CLsCode::MX_LS_MEMORY : {
						StoreAbsolute( _sState, _vVar.ui64Offset, _vVar.ui32Size, _vValue, _sStep );
						return;
					}
					default : {}
				}
			}

			/**
			 * Computes an operation.
			 *
			 * \param _oOp The operation.
			 * \param _sState The state.
			 * \return Returns the value of the output.
			 **/
			CDisasmDataFlow::MX_VALUE										Compute( const CLsCode::MX_OP &_oOp, const MX_STATE &_sState ) const {
				CDisasmDataFlow::MX_VALUE vIn[CLsCode::MX_LS_MAX_INPUTS];
				bool bConst = _oOp.vOut.ui32Size <= 8;
				for ( size_t I = 0; I < _oOp.ui8Inputs && I < CLsCode::MX_LS_MAX_INPUTS; ++I ) {
					vIn[I] = Read( _sState, _oOp.vIn[I] );
					bConst = bConst && vIn[I].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && _oOp.vIn[I].ui32Size <= 8;
				}
				const uint32_t ui32Out = _oOp.vOut.ui32Size;
				switch ( _oOp.ui8Opcode ) {
					case CLsCode::MX_LO_COPY : { return _oOp.ui8Inputs ? vIn[0] : CDisasmDataFlow::MX_VALUE(); }
					case CLsCode::MX_LO_INT_ADD : {
						if ( vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_STACK && vIn[1].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { return Stack( int64_t( vIn[0].ui64Value ) + SignExtend( vIn[1].ui64Value, _oOp.vIn[1].ui32Size ) ); }
						if ( vIn[1].ui8Kind == CDisasmDataFlow::MX_VK_STACK && vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { return Stack( int64_t( vIn[1].ui64Value ) + SignExtend( vIn[0].ui64Value, _oOp.vIn[0].ui32Size ) ); }
						break;
					}
					case CLsCode::MX_LO_INT_SUB : {
						if ( vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_STACK && vIn[1].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { return Stack( int64_t( vIn[0].ui64Value ) - SignExtend( vIn[1].ui64Value, _oOp.vIn[1].ui32Size ) ); }
						if ( vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_STACK && vIn[1].ui8Kind == CDisasmDataFlow::MX_VK_STACK ) { return Constant( vIn[0].ui64Value - vIn[1].ui64Value, ui32Out ); }
						break;
					}
					case CLsCode::MX_LO_INT_ZEXT : {}
					case CLsCode::MX_LO_INT_SEXT : {
						if ( vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_STACK ) { return vIn[0]; }
						break;
					}
					case CLsCode::MX_LO_SUBPIECE : {
						if ( vIn[0].ui8Kind == CDisasmDataFlow::MX_VK_STACK && vIn[1].ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && vIn[1].ui64Value == 0 && ui32Out >= 2 ) { return vIn[0]; }
						break;
					}
					default : {}
				}
				if ( !bConst || !_oOp.ui8Inputs ) { return CDisasmDataFlow::MX_VALUE(); }
				CLsValue lvIn[CLsCode::MX_LS_MAX_INPUTS], lvOut;
				uint32_t ui32Sizes[CLsCode::MX_LS_MAX_INPUTS];
				for ( size_t I = 0; I < _oOp.ui8Inputs && I < CLsCode::MX_LS_MAX_INPUTS; ++I ) {
					lvIn[I] = CLsValue::FromU64( vIn[I].ui64Value );
					ui32Sizes[I] = _oOp.vIn[I].ui32Size;
				}
				if ( !CLsValue::Evaluate( _oOp.ui8Opcode, lvIn, ui32Sizes, _oOp.ui8Inputs, ui32Out, lvOut ) ) { return CDisasmDataFlow::MX_VALUE(); }
				return Constant( lvOut.Low(), ui32Out );
			}

			/**
			 * Applies the effects of a call.
			 *
			 * \param _sState The state.
			 * \param _ui64Callee The function called, or UINT64_MAX if unknown.
			 * \param _vSpIn The stack pointer before the instruction.
			 * \param _ui64Next The instruction after the call.
			 **/
			void															Call( MX_STATE &_sState, uint64_t _ui64Callee, const CDisasmDataFlow::MX_VALUE &_vSpIn, uint64_t _ui64Next ) const {
				uint32_t ui32Purge = 0;
				if ( _ui64Callee == UINT64_MAX || !m_cContext.Purge( _ui64Callee, ui32Purge ) ) {
					ui32Purge = 0;
					if ( _vSpIn.ui8Kind == CDisasmDataFlow::MX_VK_STACK && _sState.bPushBase && !m_cContext.CallerCleans( _ui64Next ) ) {
						const int64_t i64Pushed = _sState.i64PushBase - int64_t( _vSpIn.ui64Value );
						if ( i64Pushed > 0 && i64Pushed < 0x10000 ) { ui32Purge = uint32_t( i64Pushed ); }
					}
				}
				CDisasmDataFlow::MX_BANK bBank = _sState.bBank;
				if ( !m_cContext.CallMapper( _ui64Callee, _sState.vRegs, bBank ) ) { bBank = CDisasmDataFlow::MX_BANK(); }
				_sState.bBank = bBank;
				const auto & vRegs = m_llLifter.Registers();
				for ( size_t I = 0; I < _sState.vRegs.size() && I < vRegs.size(); ++I ) {
					if ( I == m_sSp ) { continue; }
					if ( !m_llLifter.CalleeSaved( vRegs[I] ) ) { _sState.vRegs[I] = CDisasmDataFlow::MX_VALUE(); }
				}
				if ( _vSpIn.ui8Kind == CDisasmDataFlow::MX_VK_STACK ) {
					const int64_t i64Sp = int64_t( _vSpIn.ui64Value ) + int64_t( ui32Purge );
					_sState.vRegs[m_sSp] = Stack( i64Sp );
					_sState.vSlots.erase( std::remove_if( _sState.vSlots.begin(), _sState.vSlots.end(), [&]( const MX_SLOT &_sSlot ) { return _sSlot.i64Offset < i64Sp; } ), _sState.vSlots.end() );
					_sState.i64PushBase = i64Sp;
					_sState.bPushBase = true;
				}
				else {
					_sState.vRegs[m_sSp] = CDisasmDataFlow::MX_VALUE();
					_sState.vSlots.clear();
					_sState.bPushBase = false;
				}
				_sState.vMem.clear();
			}

			/**
			 * Runs one instruction.
			 *
			 * \param _ui64Address The instruction.
			 * \param _sIn The state before it.
			 * \param _sStep The step to fill.
			 * \param _vOut Receives the states at the addresses it continues to.
			 **/
			void															Execute( uint64_t _ui64Address, const MX_STATE &_sIn, CDisasmDataFlow::MX_STEP &_sStep, std::vector<std::pair<uint64_t, MX_STATE>> &_vOut ) {
				CLsCode::MX_TRANSLATION tTrans;
				if ( !m_cContext.Lift( _ui64Address, tTrans ) ) { return; }
				const std::vector<CLsCode::MX_OP> & vOps = tTrans.vOps;
				const size_t sOps = vOps.size();
				const CDisasmDataFlow::MX_VALUE vSpIn = _sIn.vRegs[m_sSp];
				std::vector<MX_STATE> vAt( sOps + 1 );
				std::deque<size_t> dWork;
				vAt[0] = _sIn;
				vAt[0].vTemps.clear();
				vAt[0].bPushed = false;
				dWork.push_back( 0 );
				uint32_t ui32Inner = 0;
				bool bBankSet = false, bOutSet = false;
				auto fExit = [&]( uint64_t _ui64Target, const MX_STATE &_sState ) {
					MX_STATE sOut = _sState;
					sOut.vTemps.clear();
					sOut.bPushed = false;
					const CDisasmDataFlow::MX_VALUE & vSpOut = sOut.vRegs[m_sSp];
					if ( vSpOut != vSpIn && !_sState.bPushed ) {
						if ( vSpOut.ui8Kind == CDisasmDataFlow::MX_VK_STACK ) {
							sOut.i64PushBase = int64_t( vSpOut.ui64Value );
							sOut.bPushBase = true;
						}
						else { sOut.bPushBase = false; }
					}
					if ( !bBankSet ) {
						_sStep.bBankAfter = sOut.bBank;
						bBankSet = true;
					}
					else if ( !(_sStep.bBankAfter == sOut.bBank) ) { _sStep.bBankAfter = CDisasmDataFlow::MX_BANK(); }
					if ( !bOutSet ) {
						_sStep.bBankOut = sOut.bBank;
						bOutSet = true;
					}
					else if ( !(_sStep.bBankOut == sOut.bBank) ) { _sStep.bBankOut = CDisasmDataFlow::MX_BANK(); }
					_vOut.emplace_back( _ui64Target, std::move( sOut ) );
				};
				auto fGo = [&]( size_t _sIdx, const MX_STATE &_sState ) {
					if ( _sIdx > sOps ) { return; }
					const bool bWas = vAt[_sIdx].bValid;
					bool bChanged = Meet( vAt[_sIdx], _sState );
					if ( bWas ) { bChanged = MeetSlots( vAt[_sIdx].vTemps, _sState.vTemps ) || bChanged; }
					if ( bChanged ) { dWork.push_back( _sIdx ); }
				};
				auto fResolve = [&]( uint8_t _ui8Kind, uint64_t _ui64Target ) {
					if ( _sStep.ui8Target == CDisasmDataFlow::MX_TK_NONE ) {
						_sStep.ui8Target = _ui8Kind;
						_sStep.ui64Target = _ui64Target;
					}
				};
				while ( !dWork.empty() ) {
					const size_t sStart = dWork.front();
					dWork.pop_front();
					MX_STATE sCur = vAt[sStart];
					if ( !sCur.bValid ) { continue; }
					bool bEnded = false;
					for ( size_t I = sStart; I < sOps && !bEnded; ++I ) {
						if ( ++ui32Inner > CDisasmDataFlow::MX_L_INNER ) { return; }
						const CLsCode::MX_OP & oOp = vOps[I];
						switch ( oOp.ui8Opcode ) {
							case CLsCode::MX_LO_BRANCH : {}
							case CLsCode::MX_LO_CBRANCH : {
								bool bTaken = true, bFall = false;
								if ( oOp.ui8Opcode == CLsCode::MX_LO_CBRANCH ) {
									const CDisasmDataFlow::MX_VALUE vCond = oOp.ui8Inputs > 1 ? Read( sCur, oOp.vIn[1] ) : CDisasmDataFlow::MX_VALUE();
									if ( vCond.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) {
										bTaken = vCond.ui64Value != 0;
										bFall = !bTaken;
									}
									else { bFall = true; }
								}
								if ( bTaken ) {
									if ( oOp.vIn[0].ui8Space == CLsCode::MX_LS_CONSTANT ) {
										const int64_t i64To = int64_t( I ) + int64_t( oOp.vIn[0].ui64Offset );
										if ( i64To >= 0 ) { fGo( size_t( i64To ), sCur ); }
									}
									else { fExit( oOp.vIn[0].ui64Offset, sCur ); }
								}
								if ( !bFall ) { bEnded = true; }
								break;
							}
							case CLsCode::MX_LO_BRANCHIND : {
								const CDisasmDataFlow::MX_VALUE vTarget = oOp.ui8Inputs ? Read( sCur, oOp.vIn[0] ) : CDisasmDataFlow::MX_VALUE();
								if ( vTarget.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) {
									fResolve( CDisasmDataFlow::MX_TK_JUMP, vTarget.ui64Value );
									fExit( vTarget.ui64Value, sCur );
								}
								else {
									std::vector<uint64_t> vTargets;
									m_cContext.IndirectTargets( _ui64Address, vTargets );
									for ( uint64_t ui64T : vTargets ) { fExit( ui64T, sCur ); }
								}
								bEnded = true;
								break;
							}
							case CLsCode::MX_LO_CALL : {}
							case CLsCode::MX_LO_CALLIND : {
								uint64_t ui64Callee = UINT64_MAX;
								if ( oOp.ui8Opcode == CLsCode::MX_LO_CALL ) { ui64Callee = oOp.vIn[0].ui64Offset; }
								else {
									const CDisasmDataFlow::MX_VALUE vTarget = oOp.ui8Inputs ? Read( sCur, oOp.vIn[0] ) : CDisasmDataFlow::MX_VALUE();
									if ( vTarget.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) {
										ui64Callee = vTarget.ui64Value;
										fResolve( CDisasmDataFlow::MX_TK_CALL, ui64Callee );
									}
								}
								if ( !bBankSet ) {
									_sStep.bBankAfter = sCur.bBank;
									bBankSet = true;
								}
								else if ( !(_sStep.bBankAfter == sCur.bBank) ) { _sStep.bBankAfter = CDisasmDataFlow::MX_BANK(); }
								if ( m_cContext.NoReturn( _ui64Address ) ) {
									bEnded = true;
									break;
								}
								Call( sCur, ui64Callee, vSpIn, tTrans.ui64Next );
								sCur.bPushed = true;
								break;
							}
							case CLsCode::MX_LO_RETURN : {
								const CDisasmDataFlow::MX_VALUE vTarget = oOp.ui8Inputs ? Read( sCur, oOp.vIn[0] ) : CDisasmDataFlow::MX_VALUE();
								const CDisasmDataFlow::MX_VALUE & vSpNow = sCur.vRegs[m_sSp];
								if ( vTarget.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && m_llLifter.AddressBytes() <= 2 && vSpNow.ui8Kind == CDisasmDataFlow::MX_VK_STACK && int64_t( vSpNow.ui64Value ) <= 0 ) {
									fResolve( CDisasmDataFlow::MX_TK_RETURN, vTarget.ui64Value );
									fExit( vTarget.ui64Value, sCur );
								}
								else {
									const CDisasmDataFlow::MX_VALUE & vSp = sCur.vRegs[m_sSp];
									if ( vSp.ui8Kind != CDisasmDataFlow::MX_VK_STACK ) { m_bBalanced = false; }
									else if ( !m_bRetKnown ) {
										m_i64Return = int64_t( vSp.ui64Value );
										m_bRetKnown = true;
									}
									else if ( m_i64Return != int64_t( vSp.ui64Value ) ) { m_bBalanced = false; }
									m_bReturns = true;
								}
								bEnded = true;
								break;
							}
							case CLsCode::MX_LO_LOAD : {
								const CDisasmDataFlow::MX_VALUE vAddr = oOp.ui8Inputs ? Read( sCur, oOp.vIn[0] ) : CDisasmDataFlow::MX_VALUE();
								CDisasmDataFlow::MX_VALUE vVal;
								if ( vAddr.ui8Kind == CDisasmDataFlow::MX_VK_STACK ) {
									const MX_SLOT * psSlot = FindSlot( sCur.vSlots, int64_t( vAddr.ui64Value ), oOp.vOut.ui32Size );
									if ( psSlot ) { vVal = psSlot->vValue; }
								}
								else if ( vAddr.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT && oOp.ui8Space != CLsCode::MX_LS_IO ) { vVal = LoadAbsolute( sCur, vAddr.ui64Value, oOp.vOut.ui32Size ); }
								Write( sCur, oOp.vOut, vVal, _sStep );
								break;
							}
							case CLsCode::MX_LO_STORE : {
								if ( oOp.ui8Inputs < 2 ) { break; }
								const CDisasmDataFlow::MX_VALUE vAddr = Read( sCur, oOp.vIn[0] );
								const CDisasmDataFlow::MX_VALUE vVal = Read( sCur, oOp.vIn[1] );
								const uint32_t ui32Size = oOp.vIn[1].ui32Size;
								if ( oOp.ui8Space == CLsCode::MX_LS_IO ) { break; }
								if ( vAddr.ui8Kind == CDisasmDataFlow::MX_VK_STACK ) {
									SetSlot( sCur.vSlots, int64_t( vAddr.ui64Value ), ui32Size, vVal );
									const CDisasmDataFlow::MX_VALUE & vSp = sCur.vRegs[m_sSp];
									if ( vSp.ui8Kind == CDisasmDataFlow::MX_VK_STACK && vSp.ui64Value == vAddr.ui64Value ) { sCur.bPushed = true; }
								}
								else if ( vAddr.ui8Kind == CDisasmDataFlow::MX_VK_CONSTANT ) { StoreAbsolute( sCur, vAddr.ui64Value, ui32Size, vVal, _sStep ); }
								else { sCur.vMem.clear(); }
								break;
							}
							case CLsCode::MX_LO_INTRINSIC : {
								if ( oOp.vOut.Valid() ) { Write( sCur, oOp.vOut, CDisasmDataFlow::MX_VALUE(), _sStep ); }
								if ( oOp.ui32Intrinsic == CLsCode::MX_LI_HALT ) {
									bEnded = true;
									break;
								}
								if ( oOp.ui32Intrinsic == CLsCode::MX_LI_UNSUPPORTED ) {
									for ( size_t R = 0; R < sCur.vRegs.size(); ++R ) {
										if ( R != m_sSp && m_llLifter.Registers()[R].ui8Role != CLsCode::MX_RR_SEGMENT ) { sCur.vRegs[R] = CDisasmDataFlow::MX_VALUE(); }
									}
									sCur.vMem.clear();
								}
								break;
							}
							default : {
								if ( oOp.vOut.Valid() ) { Write( sCur, oOp.vOut, Compute( oOp, sCur ), _sStep ); }
							}
						}
					}
					if ( !bEnded ) { fExit( tTrans.ui64Next, sCur ); }
				}
			}
		};

	}	// namespace


	// == Functions.
	/**
	 * Finds the step of an instruction.
	 *
	 * \param _ui64Address The address of the instruction.
	 * \return Returns the step, or nullptr.
	 **/
	const CDisasmDataFlow::MX_STEP * CDisasmDataFlow::MX_RESULT::Step( uint64_t _ui64Address ) const {
		auto aIt = std::lower_bound( vSteps.begin(), vSteps.end(), _ui64Address, []( const MX_STEP &_sS, uint64_t _ui64A ) { return _sS.ui64Address < _ui64A; } );
		return (aIt != vSteps.end() && aIt->ui64Address == _ui64Address) ? &(*aIt) : nullptr;
	}

	/**
	 * Runs a function.
	 *
	 * \param _llLifter The translator of the instruction set.
	 * \param _cContext The context.
	 * \param _ui64Entry The entry of the function.
	 * \param _bEntryBank The mapper at the entry.
	 * \param _rResult Receives the results.
	 * \return Returns false if the function could not be run (no stack pointer, or memory ran out).
	 **/
	bool CDisasmDataFlow::Run( const CLsLifter &_llLifter, const CContext &_cContext, uint64_t _ui64Entry, const MX_BANK &_bEntryBank, MX_RESULT &_rResult ) {
		try {
			CRunner rRunner( _llLifter, _cContext );
			return rRunner.Run( _ui64Entry, _bEntryBank, _rResult );
		}
		catch ( ... ) {
			_rResult = MX_RESULT();
			return false;
		}
	}

}	// namespace mx
