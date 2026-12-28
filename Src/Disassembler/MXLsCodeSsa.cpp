#include "MXLsCodeSsa.h"
#include "MXDisasmFlowGraph.h"
#include "MXLsCodeValue.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <tuple>
#include <unordered_map>
#include <unordered_set>


namespace mx {

	namespace {

		/**
		 * Makes the key of a variable without its version.
		 *
		 * \param _vVar The varnode.
		 * \return Returns the key.
		 **/
		uint64_t															VarKey( const CLsCode::MX_VARNODE &_vVar ) { return (uint64_t( _vVar.ui8Space ) << 56) | (_vVar.ui64Offset & 0x00FFFFFFFFFFFFFFULL); }

		/**
		 * Gets the inputs of an operation (the MULTIEQUAL inputs for MULTIEQUAL).
		 *
		 * \param _soOp The operation.
		 * \param _vIn Receives pointers to the inputs.
		 **/
		void																Inputs( CLsFunction::MX_SSA_OP &_soOp, std::vector<CLsCode::MX_VARNODE *> &_vIn ) {
			_vIn.clear();
			if ( _soOp.oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL ) {
				for ( auto & vV : _soOp.vPhi ) { _vIn.push_back( &vV ); }
				return;
			}
			for ( size_t I = 0; I < _soOp.oOp.ui8Inputs; ++I ) { _vIn.push_back( &_soOp.oOp.vIn[I] ); }
		}

		/**
		 * Determines whether an operation branches within its instruction.
		 *
		 * \param _oOp The operation.
		 * \return Returns true for BRANCH and CBRANCH to a constant.
		 **/
		bool																IsLocalBranch( const CLsCode::MX_OP &_oOp ) {
			return (_oOp.ui8Opcode == CLsCode::MX_LO_BRANCH || _oOp.ui8Opcode == CLsCode::MX_LO_CBRANCH) && _oOp.ui8Inputs && _oOp.vIn[0].ui8Space == CLsCode::MX_LS_CONSTANT;
		}

		/** The key of a computation for common-subexpression elimination. */
		struct MX_CSE_KEY {
			uint64_t														ui64Words[1+CLsCode::MX_LS_MAX_INPUTS*2] = {};		/**< The opcode, sizes, and inputs. */


			// == Operators.
			/**
			 * Compares two keys.
			 *
			 * \param _ckOther The other key.
			 * \return Returns true if the keys are the same.
			 **/
			bool															operator == ( const MX_CSE_KEY &_ckOther ) const { return std::equal( std::begin( ui64Words ), std::end( ui64Words ), std::begin( _ckOther.ui64Words ) ); }
		};

		/** Hashes an MX_CSE_KEY. */
		struct MX_CSE_HASH {
			/**
			 * Hashes a key.
			 *
			 * \param _ckKey The key.
			 * \return Returns the hash.
			 **/
			size_t															operator () ( const MX_CSE_KEY &_ckKey ) const {
				uint64_t ui64H = 0xCBF29CE484222325ULL;
				for ( uint64_t ui64W : _ckKey.ui64Words ) { ui64H = (ui64H ^ ui64W) * 0x100000001B3ULL; ui64H ^= ui64H >> 29; }
				return size_t( ui64H );
			}
		};

		/**
		 * Determines whether a varnode is an SSA variable (a register or a temporary).
		 *
		 * \param _vVar The varnode.
		 * \return Returns true for registers and temporaries.
		 **/
		bool																IsSsaVar( const CLsCode::MX_VARNODE &_vVar ) { return _vVar.ui8Space == CLsCode::MX_LS_REGISTER || _vVar.ui8Space == CLsCode::MX_LS_TEMP; }

		/**
		 * Makes the key of a pure computation.
		 *
		 * \param _oOp The operation.
		 * \param _ckKey Receives the key.
		 * \return Returns false if the operation cannot be merged with another.
		 **/
		bool																CseKey( const CLsCode::MX_OP &_oOp, MX_CSE_KEY &_ckKey ) {
			switch ( _oOp.ui8Opcode ) {
				case CLsCode::MX_LO_COPY : {}
				case CLsCode::MX_LO_LOAD : {}
				case CLsCode::MX_LO_STORE : {}
				case CLsCode::MX_LO_INTRINSIC : {}
				case CLsCode::MX_LO_MULTIEQUAL : { return false; }
				default : {}
			}
			if ( CLsCode::IsFlow( _oOp.ui8Opcode ) || !_oOp.ui8Inputs || _oOp.ui8Inputs > CLsCode::MX_LS_MAX_INPUTS ) { return false; }
			CLsCode::MX_VARNODE vIn[CLsCode::MX_LS_MAX_INPUTS];
			for ( size_t I = 0; I < _oOp.ui8Inputs; ++I ) {
				if ( _oOp.vIn[I].ui8Space != CLsCode::MX_LS_CONSTANT && !IsSsaVar( _oOp.vIn[I] ) ) { return false; }
				vIn[I] = _oOp.vIn[I];
			}
			switch ( _oOp.ui8Opcode ) {
				case CLsCode::MX_LO_INT_ADD : {}
				case CLsCode::MX_LO_INT_MULT : {}
				case CLsCode::MX_LO_INT_AND : {}
				case CLsCode::MX_LO_INT_OR : {}
				case CLsCode::MX_LO_INT_XOR : {}
				case CLsCode::MX_LO_INT_EQUAL : {}
				case CLsCode::MX_LO_INT_NOTEQUAL : {}
				case CLsCode::MX_LO_INT_CARRY : {}
				case CLsCode::MX_LO_INT_SCARRY : {}
				case CLsCode::MX_LO_BOOL_AND : {}
				case CLsCode::MX_LO_BOOL_OR : {}
				case CLsCode::MX_LO_BOOL_XOR : {
					if ( _oOp.ui8Inputs == 2 && std::make_tuple( vIn[1].ui8Space, vIn[1].ui64Offset, vIn[1].ui32Version, vIn[1].ui32Size ) < std::make_tuple( vIn[0].ui8Space, vIn[0].ui64Offset, vIn[0].ui32Version, vIn[0].ui32Size ) ) { std::swap( vIn[0], vIn[1] ); }
					break;
				}
				default : {}
			}
			_ckKey = MX_CSE_KEY();
			_ckKey.ui64Words[0] = (uint64_t( _oOp.ui8Opcode ) << 56) | (uint64_t( _oOp.ui8Inputs ) << 48) | _oOp.vOut.ui32Size;
			for ( size_t I = 0; I < _oOp.ui8Inputs; ++I ) {
				_ckKey.ui64Words[1+I*2] = (uint64_t( vIn[I].ui8Space ) << 56) ^ (uint64_t( vIn[I].ui32Size ) << 32) ^ vIn[I].ui32Version;
				_ckKey.ui64Words[2+I*2] = vIn[I].ui64Offset;
			}
			return true;
		}

		/**
		 * Applies algebraic identities to a pure operation of at most 8 bytes.
		 *
		 * \param _oOp The operation.
		 * \param _fDef Gets the operation that defines a variable, or nullptr.
		 * \param _fMap Replaces every use of the output with a value.
		 * \param _fRewrite Rewrites the operation in place (opcode and inputs).
		 * \param _fK Makes a constant of the size of the output.
		 **/
		template <typename tDef, typename tMap, typename tRewrite, typename tK>
		void																Identities( const CLsCode::MX_OP &_oOp, const tDef &_fDef, const tMap &_fMap, const tRewrite &_fRewrite, const tK &_fK ) {
			if ( !_oOp.ui8Inputs ) { return; }
			const uint32_t ui32Out = _oOp.vOut.ui32Size;
			const uint64_t ui64Ones = ui32Out >= 8 ? ~0ULL : ((1ULL << (ui32Out * 8)) - 1);
			const CLsCode::MX_VARNODE vA = _oOp.vIn[0];
			const CLsCode::MX_VARNODE vB = _oOp.ui8Inputs > 1 ? _oOp.vIn[1] : CLsCode::MX_VARNODE();
			const CLsCode::MX_OP * poA = _fDef( vA );
			const CLsCode::MX_OP * poB = vB.Valid() ? _fDef( vB ) : nullptr;
			const bool bBz = vB.Valid() && vB.IsConstant() && vB.ui64Offset == 0;
			const bool bAz = vA.IsConstant() && vA.ui64Offset == 0;
			const bool bSame = vB.Valid() && vA == vB && IsSsaVar( vA );
			const bool bSizeA = vA.ui32Size == ui32Out;
			const bool bSizeB = vB.Valid() && vB.ui32Size == ui32Out;
			auto fBase = [&]( const CLsCode::MX_VARNODE &_vV, const CLsCode::MX_OP * _poDef, CLsCode::MX_VARNODE &_vBase, uint64_t &_ui64Off ) {
				_vBase = _vV;
				_ui64Off = 0;
				if ( _poDef && (_poDef->ui8Opcode == CLsCode::MX_LO_INT_ADD || _poDef->ui8Opcode == CLsCode::MX_LO_INT_SUB) && _poDef->ui8Inputs == 2 &&
					_poDef->vIn[1].IsConstant() && _poDef->vIn[0].ui32Size == _vV.ui32Size && (IsSsaVar( _poDef->vIn[0] ) || _poDef->vIn[0].IsConstant()) ) {
					_vBase = _poDef->vIn[0];
					_ui64Off = _poDef->ui8Opcode == CLsCode::MX_LO_INT_ADD ? _poDef->vIn[1].ui64Offset : (0 - _poDef->vIn[1].ui64Offset);
				}
			};
			auto fInverse = []( uint8_t _ui8Op, bool &_bSwap ) -> uint8_t {
				_bSwap = true;
				switch ( _ui8Op ) {
					case CLsCode::MX_LO_INT_EQUAL : { _bSwap = false; return CLsCode::MX_LO_INT_NOTEQUAL; }
					case CLsCode::MX_LO_INT_NOTEQUAL : { _bSwap = false; return CLsCode::MX_LO_INT_EQUAL; }
					case CLsCode::MX_LO_INT_LESS : { return CLsCode::MX_LO_INT_LESSEQUAL; }
					case CLsCode::MX_LO_INT_LESSEQUAL : { return CLsCode::MX_LO_INT_LESS; }
					case CLsCode::MX_LO_INT_SLESS : { return CLsCode::MX_LO_INT_SLESSEQUAL; }
					case CLsCode::MX_LO_INT_SLESSEQUAL : { return CLsCode::MX_LO_INT_SLESS; }
					default : { return CLsCode::MX_LO_TOTAL; }
				}
			};
			switch ( _oOp.ui8Opcode ) {
				case CLsCode::MX_LO_INT_ZEXT : {}
				case CLsCode::MX_LO_INT_SEXT : {
					if ( bSizeA ) { _fMap( vA ); }
					else if ( poA && poA->ui8Opcode == _oOp.ui8Opcode ) { _fRewrite( _oOp.ui8Opcode, poA->vIn[0], CLsCode::MX_VARNODE() ); }
					break;
				}
				case CLsCode::MX_LO_SUBPIECE : {
					if ( !vB.Valid() || !vB.IsConstant() ) { break; }
					const uint64_t ui64K = vB.ui64Offset;
					if ( ui64K == 0 && bSizeA ) {
						_fMap( vA );
						break;
					}
					if ( !poA ) { break; }
					if ( (poA->ui8Opcode == CLsCode::MX_LO_INT_ZEXT || poA->ui8Opcode == CLsCode::MX_LO_INT_SEXT) && poA->ui8Inputs ) {
						const CLsCode::MX_VARNODE & vX = poA->vIn[0];
						if ( ui64K == 0 && ui32Out == vX.ui32Size ) { _fMap( vX ); }
						else if ( ui64K == 0 && ui32Out < vX.ui32Size ) { _fRewrite( CLsCode::MX_LO_SUBPIECE, vX, vB ); }
						else if ( poA->ui8Opcode == CLsCode::MX_LO_INT_ZEXT && ui64K >= vX.ui32Size ) { _fMap( _fK( 0 ) ); }
					}
					else if ( poA->ui8Opcode == CLsCode::MX_LO_PIECE && poA->ui8Inputs == 2 ) {
						const CLsCode::MX_VARNODE & vHi = poA->vIn[0];
						const CLsCode::MX_VARNODE & vLo = poA->vIn[1];
						if ( ui64K + ui32Out <= vLo.ui32Size ) {
							if ( ui64K == 0 && ui32Out == vLo.ui32Size ) { _fMap( vLo ); }
							else { _fRewrite( CLsCode::MX_LO_SUBPIECE, vLo, vB ); }
						}
						else if ( ui64K >= vLo.ui32Size && ui64K + ui32Out <= uint64_t( vLo.ui32Size ) + vHi.ui32Size ) {
							if ( ui64K == vLo.ui32Size && ui32Out == vHi.ui32Size ) { _fMap( vHi ); }
							else { _fRewrite( CLsCode::MX_LO_SUBPIECE, vHi, CLsCode::Const( ui64K - vLo.ui32Size, vB.ui32Size ) ); }
						}
					}
					else if ( poA->ui8Opcode == CLsCode::MX_LO_SUBPIECE && poA->ui8Inputs == 2 && poA->vIn[1].IsConstant() ) {
						_fRewrite( CLsCode::MX_LO_SUBPIECE, poA->vIn[0], CLsCode::Const( poA->vIn[1].ui64Offset + ui64K, vB.ui32Size ) );
					}
					break;
				}
				case CLsCode::MX_LO_PIECE : {
					if ( !vB.Valid() ) { break; }
					if ( bAz ) {
						_fRewrite( CLsCode::MX_LO_INT_ZEXT, vB, CLsCode::MX_VARNODE() );
						break;
					}
					if ( poA && poB && poA->ui8Opcode == CLsCode::MX_LO_SUBPIECE && poB->ui8Opcode == CLsCode::MX_LO_SUBPIECE && poA->ui8Inputs == 2 && poB->ui8Inputs == 2 &&
						poA->vIn[0] == poB->vIn[0] && poA->vIn[0].ui32Size == ui32Out && poB->vIn[1].IsConstant() && poB->vIn[1].ui64Offset == 0 &&
						poA->vIn[1].IsConstant() && poA->vIn[1].ui64Offset == vB.ui32Size ) { _fMap( poA->vIn[0] ); }
					break;
				}
				case CLsCode::MX_LO_BOOL_NOT : {
					if ( !poA ) { break; }
					if ( poA->ui8Opcode == CLsCode::MX_LO_BOOL_NOT && poA->ui8Inputs ) {
						if ( poA->vIn[0].ui32Size == ui32Out ) { _fMap( poA->vIn[0] ); }
						break;
					}
					bool bSwap = false;
					const uint8_t ui8Inv = fInverse( poA->ui8Opcode, bSwap );
					if ( ui8Inv != CLsCode::MX_LO_TOTAL && poA->ui8Inputs == 2 ) { _fRewrite( ui8Inv, poA->vIn[bSwap ? 1 : 0], poA->vIn[bSwap ? 0 : 1] ); }
					break;
				}
				case CLsCode::MX_LO_INT_NOT : {}
				case CLsCode::MX_LO_INT_NEG : {
					if ( poA && poA->ui8Opcode == _oOp.ui8Opcode && poA->ui8Inputs && poA->vIn[0].ui32Size == ui32Out ) { _fMap( poA->vIn[0] ); }
					break;
				}
				case CLsCode::MX_LO_BOOL_AND : {
					if ( bSame ) { _fMap( vA ); }
					else if ( bBz || bAz ) { _fMap( _fK( 0 ) ); }
					else if ( vB.Valid() && vB.IsConstant() ) { _fMap( vA ); }
					else if ( vA.IsConstant() ) { _fMap( vB ); }
					break;
				}
				case CLsCode::MX_LO_BOOL_OR : {
					if ( bSame ) { _fMap( vA ); }
					else if ( bBz ) { _fMap( vA ); }
					else if ( bAz ) { _fMap( vB ); }
					else if ( (vB.Valid() && vB.IsConstant()) || vA.IsConstant() ) { _fMap( _fK( 1 ) ); }
					break;
				}
				case CLsCode::MX_LO_BOOL_XOR : {
					if ( bSame ) { _fMap( _fK( 0 ) ); }
					else if ( bBz ) { _fMap( vA ); }
					else if ( bAz ) { _fMap( vB ); }
					break;
				}
				case CLsCode::MX_LO_INT_ADD : {}
				case CLsCode::MX_LO_INT_SUB : {
					if ( !vB.Valid() ) { break; }
					const bool bAdd = _oOp.ui8Opcode == CLsCode::MX_LO_INT_ADD;
					if ( bBz && bSizeA ) {
						_fMap( vA );
						break;
					}
					if ( bAdd && bAz && bSizeB ) {
						_fMap( vB );
						break;
					}
					if ( !bSizeA || !bSizeB ) { break; }
					CLsCode::MX_VARNODE vBaseA, vBaseB;
					uint64_t ui64OffA, ui64OffB;
					fBase( vA, poA, vBaseA, ui64OffA );
					fBase( vB, poB, vBaseB, ui64OffB );
					if ( !bAdd && vBaseA == vBaseB ) {
						_fMap( _fK( ui64OffA - ui64OffB ) );
						break;
					}
					if ( vB.IsConstant() && !(vBaseA == vA) ) {
						const uint64_t ui64Net = (ui64OffA + (bAdd ? vB.ui64Offset : (0 - vB.ui64Offset))) & ui64Ones;
						if ( ui64Net == 0 ) { _fMap( vBaseA ); }
						else if ( ui64Net & ((ui64Ones >> 1) + 1) ) { _fRewrite( CLsCode::MX_LO_INT_SUB, vBaseA, _fK( 0 - ui64Net ) ); }
						else { _fRewrite( CLsCode::MX_LO_INT_ADD, vBaseA, _fK( ui64Net ) ); }
						break;
					}
					if ( bSame && !bAdd ) { _fMap( _fK( 0 ) ); }
					break;
				}
				case CLsCode::MX_LO_INT_OR : {}
				case CLsCode::MX_LO_INT_XOR : {
					if ( !vB.Valid() ) { break; }
					if ( bBz && bSizeA ) { _fMap( vA ); }
					else if ( bAz && bSizeB ) { _fMap( vB ); }
					else if ( bSame && _oOp.ui8Opcode == CLsCode::MX_LO_INT_XOR ) { _fMap( _fK( 0 ) ); }
					else if ( bSame ) { _fMap( vA ); }
					else if ( _oOp.ui8Opcode == CLsCode::MX_LO_INT_OR && vB.IsConstant() && (vB.ui64Offset & ui64Ones) == ui64Ones ) { _fMap( _fK( ui64Ones ) ); }
					break;
				}
				case CLsCode::MX_LO_INT_LEFT : {}
				case CLsCode::MX_LO_INT_RIGHT : {}
				case CLsCode::MX_LO_INT_SRIGHT : {
					if ( bBz && bSizeA ) { _fMap( vA ); }
					else if ( bAz && _oOp.ui8Opcode != CLsCode::MX_LO_INT_SRIGHT ) { _fMap( _fK( 0 ) ); }
					break;
				}
				case CLsCode::MX_LO_INT_AND : {
					if ( !vB.Valid() ) { break; }
					if ( bBz || bAz ) { _fMap( _fK( 0 ) ); }
					else if ( vB.IsConstant() && (vB.ui64Offset & ui64Ones) == ui64Ones && bSizeA ) { _fMap( vA ); }
					else if ( bSame ) { _fMap( vA ); }
					else if ( vB.IsConstant() && bSizeA && poA && poA->ui8Opcode == CLsCode::MX_LO_INT_ZEXT && poA->ui8Inputs && poA->vIn[0].ui32Size < 8 ) {
						const uint64_t ui64Src = (1ULL << (poA->vIn[0].ui32Size * 8)) - 1;
						if ( (vB.ui64Offset & ui64Src) == ui64Src ) { _fMap( vA ); }
					}
					break;
				}
				case CLsCode::MX_LO_INT_MULT : {
					if ( !vB.Valid() ) { break; }
					if ( bBz || bAz ) { _fMap( _fK( 0 ) ); }
					else if ( vB.IsConstant() && vB.ui64Offset == 1 && bSizeA ) { _fMap( vA ); }
					else if ( vA.IsConstant() && vA.ui64Offset == 1 && bSizeB ) { _fMap( vB ); }
					break;
				}
				case CLsCode::MX_LO_INT_EQUAL : {}
				case CLsCode::MX_LO_INT_NOTEQUAL : {
					if ( !vB.Valid() || vA.ui32Size != vB.ui32Size ) { break; }
					const bool bEq = _oOp.ui8Opcode == CLsCode::MX_LO_INT_EQUAL;
					if ( bSame ) {
						_fMap( _fK( bEq ? 1 : 0 ) );
						break;
					}
					CLsCode::MX_VARNODE vBaseA, vBaseB;
					uint64_t ui64OffA, ui64OffB;
					fBase( vA, poA, vBaseA, ui64OffA );
					fBase( vB, poB, vBaseB, ui64OffB );
					const uint64_t ui64M = vA.ui32Size >= 8 ? ~0ULL : ((1ULL << (vA.ui32Size * 8)) - 1);
					if ( vBaseA == vBaseB && IsSsaVar( vBaseA ) ) {
						_fMap( _fK( (((ui64OffA - ui64OffB) & ui64M) == 0) == bEq ? 1 : 0 ) );
						break;
					}
					if ( vB.IsConstant() && !(vBaseA == vA) && IsSsaVar( vBaseA ) ) {
						_fRewrite( _oOp.ui8Opcode, vBaseA, CLsCode::Const( (vB.ui64Offset - ui64OffA) & ui64M, vA.ui32Size ) );
						break;
					}
					if ( bBz && poA && poA->ui8Opcode == CLsCode::MX_LO_INT_ZEXT && poA->ui8Inputs ) {
						_fRewrite( _oOp.ui8Opcode, poA->vIn[0], CLsCode::Const( 0, poA->vIn[0].ui32Size ) );
						break;
					}
					if ( bBz && poA && poA->ui8Opcode == CLsCode::MX_LO_INT_SUB && poA->ui8Inputs == 2 && poA->vIn[0].ui32Size == poA->vIn[1].ui32Size ) {
						_fRewrite( _oOp.ui8Opcode, poA->vIn[0], poA->vIn[1] );
						break;
					}
					if ( bBz && ui32Out == 1 && vA.ui32Size == 1 && poA && poA->ui8Opcode >= CLsCode::MX_LO_INT_EQUAL && poA->ui8Opcode <= CLsCode::MX_LO_INT_LESSEQUAL ) {
						if ( !bEq ) { _fMap( vA ); }
						else {
							bool bSwap = false;
							const uint8_t ui8Inv = fInverse( poA->ui8Opcode, bSwap );
							if ( ui8Inv != CLsCode::MX_LO_TOTAL && poA->ui8Inputs == 2 ) { _fRewrite( ui8Inv, poA->vIn[bSwap ? 1 : 0], poA->vIn[bSwap ? 0 : 1] ); }
						}
					}
					break;
				}
				case CLsCode::MX_LO_INT_LESSEQUAL : {}
				case CLsCode::MX_LO_INT_SLESSEQUAL : {
					if ( bSame ) { _fMap( _fK( 1 ) ); }
					else if ( _oOp.ui8Opcode == CLsCode::MX_LO_INT_LESSEQUAL && bAz ) { _fMap( _fK( 1 ) ); }
					break;
				}
				case CLsCode::MX_LO_INT_LESS : {}
				case CLsCode::MX_LO_INT_SLESS : {
					if ( bSame ) { _fMap( _fK( 0 ) ); }
					else if ( _oOp.ui8Opcode == CLsCode::MX_LO_INT_LESS && bBz ) { _fMap( _fK( 0 ) ); }
					break;
				}
				case CLsCode::MX_LO_INT_CARRY : {}
				case CLsCode::MX_LO_INT_SCARRY : {}
				case CLsCode::MX_LO_INT_SBORROW : {
					if ( bBz ) { _fMap( _fK( 0 ) ); }
					else if ( bAz && _oOp.ui8Opcode != CLsCode::MX_LO_INT_SBORROW ) { _fMap( _fK( 0 ) ); }
					break;
				}
				default : {}
			}
		}

	}	// namespace


	/**
	 * Builds the SSA form of the function that holds an address.
	 *
	 * \param _ddDoc The document.
	 * \param _ui64Address The address.
	 * \return Returns an MX_BUILD_RESULTS value.
	 **/
	uint8_t CLsFunction::Build( const CDisasmDocument &_ddDoc, uint64_t _ui64Address ) {
		m_vBlocks.clear();
		m_vOrder.clear();
		m_vDomIn.clear();
		m_vDomOut.clear();
		m_sStats = MX_STATS();
		m_vObservable.clear();
		m_ui32Vars = 0;
		m_pllLifter = _ddDoc.Arch() ? _ddDoc.Arch()->Lifter() : nullptr;
		if ( !m_pllLifter ) { return MX_FR_NO_LIFTER; }
		try {
			CDisasmFlowGraph dfgGraph;
			const uint8_t ui8R = dfgGraph.Build( _ddDoc, _ui64Address );
			if ( ui8R == CDisasmFlowGraph::MX_BR_TOO_LARGE ) { return MX_FR_TOO_LARGE; }
			if ( ui8R != CDisasmFlowGraph::MX_BR_OK ) { return ui8R == CDisasmFlowGraph::MX_BR_FAILED ? uint8_t( MX_FR_FAILED ) : uint8_t( MX_FR_NO_FUNCTION ); }
			m_ui64Start = dfgGraph.Start();
			for ( const auto & rReg : m_pllLifter->Registers() ) {
				if ( rReg.ui8Role == CLsCode::MX_RR_PROGRAM_COUNTER ) { continue; }
				if ( rReg.ui8Role == CLsCode::MX_RR_FLAG && !m_pllLifter->FlagsLiveAcrossCalls() ) { continue; }
				m_vObservable.push_back( CLsCode::Reg( rReg.ui64Offset, rReg.ui32Size ) );
			}

			const std::vector<CDisasmFlowGraph::MX_BLOCK> & vGraph = dfgGraph.Blocks();
			std::map<uint64_t, uint32_t> mFirstBlock;
			std::vector<std::vector<MX_FLAT_OP>> vFlat( vGraph.size() );
			uint64_t ui64NextTemp = 0;
			size_t sTotalOps = 0;
			CLsCode::MX_TRANSLATION tTrans;
			std::vector<CLsCode::MX_OP> vNorm;
			std::vector<size_t> vMap;
			for ( size_t G = 0; G < vGraph.size(); ++G ) {
				const CDisasmFlowGraph::MX_BLOCK & bBlock = vGraph[G];
				if ( bBlock.ui8Flags & CDisasmFlowGraph::MX_BF_EXTERNAL ) { continue; }
				for ( uint64_t ui64Instr : bBlock.vInstructions ) {
					MX_DIS_INSTRUCTION diInstr;
					++m_sStats.sInstructions;
					bool bOk = _ddDoc.Decode( ui64Instr, diInstr ) && m_pllLifter->Lift( diInstr, tTrans );
					if ( !bOk ) {
						tTrans = CLsCode::MX_TRANSLATION();
						tTrans.ui64Address = ui64Instr;
						tTrans.ui64Next = diInstr.ui8Size ? diInstr.ui64NextAddress : ui64Instr + 1;
						CLsCode::MX_OP oOp;
						oOp.ui8Opcode = CLsCode::MX_LO_INTRINSIC;
						oOp.ui32Intrinsic = CLsCode::MX_LI_UNSUPPORTED;
						oOp.ui64Address = ui64Instr;
						tTrans.vOps.push_back( oOp );
						tTrans.bExact = false;
					}
					if ( !tTrans.bExact ) { ++m_sStats.sInexact; }
					const uint64_t ui64Base = ui64NextTemp;
					ui64NextTemp += tTrans.ui32TempBytes + 8;
					vNorm.clear();
					vMap.assign( tTrans.vOps.size() + 1, 0 );
					std::vector<size_t> vOldTarget;
					for ( size_t I = 0; I < tTrans.vOps.size(); ++I ) {
						vMap[I] = vNorm.size();
						const size_t sBefore = vNorm.size();
						Normalize( tTrans.vOps[I], vNorm, ui64Base, ui64NextTemp );
						vOldTarget.resize( vNorm.size(), SIZE_MAX );
						if ( IsLocalBranch( tTrans.vOps[I] ) ) {
							for ( size_t J = sBefore; J < vNorm.size(); ++J ) {
								if ( IsLocalBranch( vNorm[J] ) ) { vOldTarget[J] = size_t( int64_t( I ) + int64_t( tTrans.vOps[I].vIn[0].ui64Offset ) ); }
							}
						}
					}
					vMap[tTrans.vOps.size()] = vNorm.size();
					std::vector<MX_FLAT_OP> & vDst = vFlat[G];
					const size_t sStart = vDst.size();
					for ( size_t J = 0; J < vNorm.size(); ++J ) {
						MX_FLAT_OP foOp;
						foOp.oOp = vNorm[J];
						foOp.ui64Next = tTrans.ui64Next;
						if ( vOldTarget[J] != SIZE_MAX ) { foOp.sTarget = sStart + vMap[std::min( vOldTarget[J], tTrans.vOps.size() )]; }
						vDst.push_back( foOp );
					}
					if ( vDst.size() == sStart ) {
						MX_FLAT_OP foOp;
						foOp.oOp.ui8Opcode = CLsCode::MX_LO_COPY;
						foOp.oOp.ui64Address = ui64Instr;
						foOp.oOp.ui8Inputs = 0;
						foOp.ui64Next = tTrans.ui64Next;
						foOp.sTarget = SIZE_MAX - 1;
						vDst.push_back( foOp );
					}
					vDst.back().bLastOfInstruction = true;
					sTotalOps += vDst.size() - sStart;
					if ( sTotalOps > MX_FL_MAX_OPS ) { return MX_FR_TOO_LARGE; }
				}
			}

			std::vector<std::vector<uint32_t>> vBlocksOf( vGraph.size() );
			std::vector<std::vector<size_t>> vStarts( vGraph.size() );
			for ( size_t G = 0; G < vGraph.size(); ++G ) {
				const std::vector<MX_FLAT_OP> & vOps = vFlat[G];
				if ( vOps.empty() ) { continue; }
				std::vector<uint8_t> vLeader( vOps.size() + 1, 0 );
				vLeader[0] = 1;
				for ( size_t I = 0; I < vOps.size(); ++I ) {
					const CLsCode::MX_OP & oOp = vOps[I].oOp;
					if ( vOps[I].sTarget < vOps.size() ) { vLeader[vOps[I].sTarget] = 1; }
					if ( CLsCode::IsFlow( oOp.ui8Opcode ) && oOp.ui8Opcode != CLsCode::MX_LO_CALL && oOp.ui8Opcode != CLsCode::MX_LO_CALLIND ) { vLeader[I+1] = 1; }
				}
				for ( size_t I = 0; I < vOps.size(); ++I ) {
					if ( !vLeader[I] ) { continue; }
					vStarts[G].push_back( I );
					vBlocksOf[G].push_back( uint32_t( m_vBlocks.size() ) );
					MX_SSA_BLOCK sbBlock;
					sbBlock.ui64Address = vOps[I].oOp.ui64Address;
					m_vBlocks.push_back( sbBlock );
				}
				mFirstBlock.emplace( vGraph[G].ui64Start, vBlocksOf[G][0] );
			}
			if ( m_vBlocks.empty() ) { return MX_FR_NO_FUNCTION; }
			auto aEntry = mFirstBlock.find( m_ui64Start );
			if ( aEntry != mFirstBlock.end() && aEntry->second != 0 ) {
				std::swap( m_vBlocks[0], m_vBlocks[aEntry->second] );
				for ( auto & vList : vBlocksOf ) {
					for ( auto & ui32B : vList ) {
						if ( ui32B == 0 ) { ui32B = aEntry->second; }
						else if ( ui32B == aEntry->second ) { ui32B = 0; }
					}
				}
				for ( auto & pFirst : mFirstBlock ) {
					if ( pFirst.second == 0 ) { pFirst.second = aEntry->second; }
					else if ( pFirst.second == aEntry->second ) { pFirst.second = 0; }
				}
			}
			auto fBlockAt = [&]( uint64_t _ui64Addr ) -> uint32_t {
				auto aIt = mFirstBlock.find( _ui64Addr );
				return aIt == mFirstBlock.end() ? MX_FL_NO_BLOCK : aIt->second;
			};

			for ( size_t G = 0; G < vGraph.size(); ++G ) {
				const std::vector<MX_FLAT_OP> & vOps = vFlat[G];
				if ( vOps.empty() ) { continue; }
				const std::vector<size_t> & vSt = vStarts[G];
				for ( size_t K = 0; K < vSt.size(); ++K ) {
					const uint32_t ui32B = vBlocksOf[G][K];
					MX_SSA_BLOCK & sbBlock = m_vBlocks[ui32B];
					const size_t sEnd = K + 1 < vSt.size() ? vSt[K+1] : vOps.size();
					for ( size_t I = vSt[K]; I < sEnd; ++I ) {
						if ( vOps[I].sTarget == SIZE_MAX - 1 ) { continue; }
						MX_SSA_OP soOp;
						soOp.oOp = vOps[I].oOp;
						sbBlock.vOps.push_back( soOp );
					}
					const MX_FLAT_OP & foLast = vOps[sEnd-1];
					const CLsCode::MX_OP & oLast = foLast.oOp;
					auto fLocal = [&]( size_t _sTarget ) {
						const size_t sIdx = std::upper_bound( vSt.begin(), vSt.end(), _sTarget ) - vSt.begin();
						if ( _sTarget >= vOps.size() ) { return fBlockAt( foLast.ui64Next ); }
						return sIdx ? vBlocksOf[G][sIdx-1] : MX_FL_NO_BLOCK;
					};
					auto fFall = [&]() -> uint32_t {
						if ( sEnd < vOps.size() ) { return vBlocksOf[G][K+1]; }
						if ( vGraph[G].ui8Flags & CDisasmFlowGraph::MX_BF_NO_RETURN ) { return MX_FL_NO_BLOCK; }
						return fBlockAt( foLast.ui64Next );
					};
					std::vector<uint32_t> vSucc;
					bool bExit = false;
					if ( IsLocalBranch( oLast ) ) {
						vSucc.push_back( fLocal( foLast.sTarget ) );
						if ( !sbBlock.vOps.empty() && IsLocalBranch( sbBlock.vOps.back().oOp ) ) { sbBlock.vOps.back().oOp.vIn[0] = CLsCode::Const( vSucc.back(), 4 ); }
						if ( oLast.ui8Opcode == CLsCode::MX_LO_CBRANCH ) { vSucc.push_back( fFall() ); }
					}
					else if ( oLast.ui8Opcode == CLsCode::MX_LO_BRANCH || oLast.ui8Opcode == CLsCode::MX_LO_CBRANCH ) {
						const uint32_t ui32T = oLast.ui8Inputs ? fBlockAt( oLast.vIn[0].ui64Offset ) : MX_FL_NO_BLOCK;
						if ( ui32T == MX_FL_NO_BLOCK ) { bExit = true; }
						else { vSucc.push_back( ui32T ); }
						if ( oLast.ui8Opcode == CLsCode::MX_LO_CBRANCH ) { vSucc.push_back( fFall() ); }
					}
					else if ( oLast.ui8Opcode == CLsCode::MX_LO_BRANCHIND ) {
						for ( const auto & eEdge : dfgGraph.Edges() ) {
							if ( eEdge.ui32From != G || eEdge.ui8Kind != CDisasmFlowGraph::MX_EK_CASE ) { continue; }
							vSucc.push_back( fBlockAt( vGraph[eEdge.ui32To].ui64Start ) );
						}
						bExit = vSucc.empty();
					}
					else if ( oLast.ui8Opcode == CLsCode::MX_LO_RETURN ) { bExit = true; }
					else { vSucc.push_back( fFall() ); }
					for ( uint32_t ui32S : vSucc ) {
						if ( ui32S == MX_FL_NO_BLOCK ) {
							bExit = true;
							continue;
						}
						if ( std::find( sbBlock.vSucc.begin(), sbBlock.vSucc.end(), ui32S ) == sbBlock.vSucc.end() ) { sbBlock.vSucc.push_back( ui32S ); }
					}
					sbBlock.bExit = bExit || sbBlock.vSucc.empty();
				}
			}
			for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
				for ( uint32_t ui32S : m_vBlocks[B].vSucc ) { m_vBlocks[ui32S].vPred.push_back( B ); }
			}
			if ( !m_vBlocks[0].vPred.empty() ) {
				for ( auto & sbBlock : m_vBlocks ) {
					for ( auto & ui32S : sbBlock.vSucc ) { ++ui32S; }
					for ( auto & ui32P : sbBlock.vPred ) { ++ui32P; }
					if ( !sbBlock.vOps.empty() && IsLocalBranch( sbBlock.vOps.back().oOp ) && sbBlock.vOps.back().oOp.vIn[0].ui64Offset != MX_FL_NO_BLOCK ) { ++sbBlock.vOps.back().oOp.vIn[0].ui64Offset; }
				}
				MX_SSA_BLOCK sbEntry;
				sbEntry.ui64Address = m_vBlocks[0].ui64Address;
				sbEntry.vSucc.push_back( 1 );
				m_vBlocks.insert( m_vBlocks.begin(), sbEntry );
				m_vBlocks[1].vPred.push_back( 0 );
			}
			for ( const auto & sbBlock : m_vBlocks ) { m_sStats.sOpsLifted += sbBlock.vOps.size(); }

			Dominators( m_vOrder );
			ToSsa( m_vOrder );
			return MX_FR_OK;
		}
		catch ( ... ) {
			m_vBlocks.clear();
			return MX_FR_FAILED;
		}
	}

	/**
	 * Rewrites the partial registers of an operation as parts of their parents and appends the result.
	 *
	 * \param _oOp The operation.
	 * \param _vOut Receives the operations.
	 * \param _ui64TempBase The offset added to temporaries.
	 * \param _ui64NextTemp The next free temporary offset (updated).
	 **/
	void CLsFunction::Normalize( const CLsCode::MX_OP &_oOp, std::vector<CLsCode::MX_OP> &_vOut, uint64_t _ui64TempBase, uint64_t &_ui64NextTemp ) const {
		CLsCode::MX_OP oOp = _oOp;
		auto fTemp = [&]( uint32_t _ui32Size ) {
			CLsCode::MX_VARNODE vT;
			vT.ui8Space = CLsCode::MX_LS_TEMP;
			vT.ui32Size = _ui32Size;
			vT.ui64Offset = _ui64NextTemp;
			_ui64NextTemp += std::max<uint64_t>( (_ui32Size + 7) & ~7U, 8 );
			return vT;
		};
		auto fEmit = [&]( uint8_t _ui8Op, const CLsCode::MX_VARNODE &_vDst, const CLsCode::MX_VARNODE &_vA, const CLsCode::MX_VARNODE &_vB ) {
			CLsCode::MX_OP oNew;
			oNew.ui8Opcode = _ui8Op;
			oNew.ui64Address = _oOp.ui64Address;
			oNew.vOut = _vDst;
			oNew.vIn[0] = _vA;
			oNew.ui8Inputs = 1;
			if ( _vB.Valid() ) {
				oNew.vIn[1] = _vB;
				oNew.ui8Inputs = 2;
			}
			_vOut.push_back( oNew );
		};
		auto fRename = [&]( CLsCode::MX_VARNODE &_vV ) {
			if ( _vV.ui8Space == CLsCode::MX_LS_TEMP ) { _vV.ui64Offset += _ui64TempBase; }
		};
		const bool bLocal = IsLocalBranch( oOp );
		for ( size_t I = 0; I < oOp.ui8Inputs; ++I ) {
			if ( I == 0 && bLocal ) { continue; }
			CLsCode::MX_VARNODE & vIn = oOp.vIn[I];
			fRename( vIn );
			if ( vIn.ui8Space != CLsCode::MX_LS_REGISTER ) { continue; }
			const size_t sParent = m_pllLifter->ParentOf( vIn );
			if ( sParent == SIZE_MAX ) { continue; }
			const CLsCode::MX_REGISTER & rReg = m_pllLifter->Registers()[sParent];
			if ( rReg.ui64Offset == vIn.ui64Offset && rReg.ui32Size == vIn.ui32Size ) { continue; }
			const CLsCode::MX_VARNODE vT = fTemp( vIn.ui32Size );
			fEmit( CLsCode::MX_LO_SUBPIECE, vT, CLsCode::Reg( rReg.ui64Offset, rReg.ui32Size ), CLsCode::Const( vIn.ui64Offset - rReg.ui64Offset, 1 ) );
			vIn = vT;
		}
		fRename( oOp.vOut );
		CLsCode::MX_VARNODE vPartial;
		size_t sParent = SIZE_MAX;
		if ( oOp.vOut.ui8Space == CLsCode::MX_LS_REGISTER ) {
			sParent = m_pllLifter->ParentOf( oOp.vOut );
			if ( sParent != SIZE_MAX ) {
				const CLsCode::MX_REGISTER & rReg = m_pllLifter->Registers()[sParent];
				if ( rReg.ui64Offset != oOp.vOut.ui64Offset || rReg.ui32Size != oOp.vOut.ui32Size ) {
					vPartial = oOp.vOut;
					oOp.vOut = fTemp( vPartial.ui32Size );
				}
			}
		}
		_vOut.push_back( oOp );
		if ( !vPartial.Valid() ) { return; }
		const CLsCode::MX_REGISTER & rReg = m_pllLifter->Registers()[sParent];
		const CLsCode::MX_VARNODE vFull = CLsCode::Reg( rReg.ui64Offset, rReg.ui32Size );
		const uint32_t ui32Lo = uint32_t( vPartial.ui64Offset - rReg.ui64Offset );
		const uint32_t ui32Hi = rReg.ui32Size - ui32Lo - vPartial.ui32Size;
		CLsCode::MX_VARNODE vVal = oOp.vOut;
		if ( ui32Lo ) {
			const CLsCode::MX_VARNODE vLo = fTemp( ui32Lo );
			fEmit( CLsCode::MX_LO_SUBPIECE, vLo, vFull, CLsCode::Const( 0, 1 ) );
			const CLsCode::MX_VARNODE vCat = fTemp( ui32Lo + vPartial.ui32Size );
			fEmit( CLsCode::MX_LO_PIECE, vCat, vVal, vLo );
			vVal = vCat;
		}
		if ( ui32Hi ) {
			const CLsCode::MX_VARNODE vHi = fTemp( ui32Hi );
			fEmit( CLsCode::MX_LO_SUBPIECE, vHi, vFull, CLsCode::Const( ui32Lo + vPartial.ui32Size, 1 ) );
			fEmit( CLsCode::MX_LO_PIECE, vFull, vHi, vVal );
		}
		else { fEmit( CLsCode::MX_LO_COPY, vFull, vVal, CLsCode::MX_VARNODE() ); }
	}

	/**
	 * Computes the immediate dominators.
	 *
	 * \param _vOrder Receives the blocks in reverse postorder.
	 **/
	void CLsFunction::Dominators( std::vector<uint32_t> &_vOrder ) {
		const uint32_t ui32N = uint32_t( m_vBlocks.size() );
		std::vector<uint32_t> vPost;
		std::vector<uint8_t> vSeen( ui32N, 0 );
		std::vector<std::pair<uint32_t, size_t>> vStack;
		vStack.emplace_back( 0, 0 );
		vSeen[0] = 1;
		while ( !vStack.empty() ) {
			const uint32_t ui32B = vStack.back().first;
			if ( vStack.back().second < m_vBlocks[ui32B].vSucc.size() ) {
				const uint32_t ui32S = m_vBlocks[ui32B].vSucc[vStack.back().second++];
				if ( !vSeen[ui32S] ) {
					vSeen[ui32S] = 1;
					vStack.emplace_back( ui32S, 0 );
				}
			}
			else {
				vPost.push_back( ui32B );
				vStack.pop_back();
			}
		}
		_vOrder.assign( vPost.rbegin(), vPost.rend() );
		std::vector<uint32_t> vRpo( ui32N, MX_FL_NO_BLOCK );
		for ( uint32_t I = 0; I < uint32_t( _vOrder.size() ); ++I ) { vRpo[_vOrder[I]] = I; }
		for ( auto & sbBlock : m_vBlocks ) { sbBlock.ui32Idom = MX_FL_NO_BLOCK; }
		m_vBlocks[0].ui32Idom = 0;
		auto fIntersect = [&]( uint32_t _ui32A, uint32_t _ui32B ) {
			while ( _ui32A != _ui32B ) {
				while ( vRpo[_ui32A] > vRpo[_ui32B] ) { _ui32A = m_vBlocks[_ui32A].ui32Idom; }
				while ( vRpo[_ui32B] > vRpo[_ui32A] ) { _ui32B = m_vBlocks[_ui32B].ui32Idom; }
			}
			return _ui32A;
		};
		for ( bool bChanged = true; bChanged; ) {
			bChanged = false;
			for ( size_t I = 1; I < _vOrder.size(); ++I ) {
				const uint32_t ui32B = _vOrder[I];
				uint32_t ui32New = MX_FL_NO_BLOCK;
				for ( uint32_t ui32P : m_vBlocks[ui32B].vPred ) {
					if ( vRpo[ui32P] == MX_FL_NO_BLOCK || m_vBlocks[ui32P].ui32Idom == MX_FL_NO_BLOCK ) { continue; }
					ui32New = ui32New == MX_FL_NO_BLOCK ? ui32P : fIntersect( ui32P, ui32New );
				}
				if ( ui32New != MX_FL_NO_BLOCK && m_vBlocks[ui32B].ui32Idom != ui32New ) {
					m_vBlocks[ui32B].ui32Idom = ui32New;
					bChanged = true;
				}
			}
		}
		for ( uint32_t B = 0; B < ui32N; ++B ) {
			if ( vRpo[B] != MX_FL_NO_BLOCK ) { continue; }
			m_vBlocks[B].vOps.clear();
			for ( uint32_t ui32S : m_vBlocks[B].vSucc ) {
				auto & vP = m_vBlocks[ui32S].vPred;
				vP.erase( std::remove( vP.begin(), vP.end(), B ), vP.end() );
			}
			m_vBlocks[B].vSucc.clear();
			m_vBlocks[B].vPred.clear();
			m_vBlocks[B].bExit = false;
		}
		std::vector<std::vector<uint32_t>> vChildren( ui32N );
		for ( size_t I = 1; I < _vOrder.size(); ++I ) {
			const uint32_t ui32B = _vOrder[I];
			if ( m_vBlocks[ui32B].ui32Idom != MX_FL_NO_BLOCK && m_vBlocks[ui32B].ui32Idom != ui32B ) { vChildren[m_vBlocks[ui32B].ui32Idom].push_back( ui32B ); }
		}
		m_vDomIn.assign( ui32N, MX_FL_NO_BLOCK );
		m_vDomOut.assign( ui32N, 0 );
		uint32_t ui32Clock = 0;
		std::vector<std::pair<uint32_t, size_t>> vWalk;
		vWalk.emplace_back( 0, 0 );
		m_vDomIn[0] = ui32Clock++;
		while ( !vWalk.empty() ) {
			const uint32_t ui32B = vWalk.back().first;
			if ( vWalk.back().second < vChildren[ui32B].size() ) {
				const uint32_t ui32C = vChildren[ui32B][vWalk.back().second++];
				m_vDomIn[ui32C] = ui32Clock++;
				vWalk.emplace_back( ui32C, 0 );
			}
			else {
				m_vDomOut[ui32B] = ui32Clock++;
				vWalk.pop_back();
			}
		}
	}

	/**
	 * Builds SSA form: places MULTIEQUAL operations and renames variables.
	 *
	 * \param _vOrder The blocks in reverse postorder.
	 **/
	void CLsFunction::ToSsa( const std::vector<uint32_t> &_vOrder ) {
		const uint32_t ui32N = uint32_t( m_vBlocks.size() );
		std::unordered_map<uint64_t, uint32_t> mVars;
		std::vector<CLsCode::MX_VARNODE> vVarNodes;
		auto fVar = [&]( const CLsCode::MX_VARNODE &_vV ) -> uint32_t {
			auto aIt = mVars.find( VarKey( _vV ) );
			if ( aIt != mVars.end() ) { return aIt->second; }
			const uint32_t ui32Id = uint32_t( vVarNodes.size() );
			mVars.emplace( VarKey( _vV ), ui32Id );
			CLsCode::MX_VARNODE vBare = _vV;
			vBare.ui32Version = 0;
			vVarNodes.push_back( vBare );
			return ui32Id;
		};
		for ( const auto & vV : m_vObservable ) { fVar( vV ); }
		std::vector<std::vector<uint32_t>> vDefSites;
		std::vector<uint8_t> vGlobal;
		std::vector<uint32_t> vKilled;
		for ( uint32_t B = 0; B < ui32N; ++B ) {
			vKilled.clear();
			for ( auto & soOp : m_vBlocks[B].vOps ) {
				const bool bLocal = IsLocalBranch( soOp.oOp );
				for ( size_t I = 0; I < soOp.oOp.ui8Inputs; ++I ) {
					if ( I == 0 && bLocal ) { continue; }
					if ( !IsVar( soOp.oOp.vIn[I] ) ) { continue; }
					const uint32_t ui32V = fVar( soOp.oOp.vIn[I] );
					if ( vGlobal.size() <= ui32V ) { vGlobal.resize( ui32V + 1, 0 ); }
					if ( std::find( vKilled.begin(), vKilled.end(), ui32V ) == vKilled.end() ) { vGlobal[ui32V] = 1; }
				}
				if ( soOp.oOp.ui8Opcode == CLsCode::MX_LO_CALL || soOp.oOp.ui8Opcode == CLsCode::MX_LO_CALLIND ) {
					for ( const auto & vV : m_vObservable ) {
						const uint32_t ui32V = fVar( vV );
						if ( vGlobal.size() <= ui32V ) { vGlobal.resize( ui32V + 1, 0 ); }
						if ( std::find( vKilled.begin(), vKilled.end(), ui32V ) == vKilled.end() ) { vGlobal[ui32V] = 1; }
					}
				}
				if ( IsVar( soOp.oOp.vOut ) ) {
					const uint32_t ui32V = fVar( soOp.oOp.vOut );
					if ( vDefSites.size() <= ui32V ) { vDefSites.resize( ui32V + 1 ); }
					if ( vDefSites[ui32V].empty() || vDefSites[ui32V].back() != B ) { vDefSites[ui32V].push_back( B ); }
					vKilled.push_back( ui32V );
				}
			}
			if ( m_vBlocks[B].bExit ) {
				for ( const auto & vV : m_vObservable ) {
					const uint32_t ui32V = fVar( vV );
					if ( vGlobal.size() <= ui32V ) { vGlobal.resize( ui32V + 1, 0 ); }
					if ( std::find( vKilled.begin(), vKilled.end(), ui32V ) == vKilled.end() ) { vGlobal[ui32V] = 1; }
				}
			}
		}
		const uint32_t ui32Vars = uint32_t( vVarNodes.size() );
		m_ui32Vars = ui32Vars;
		vDefSites.resize( ui32Vars );
		vGlobal.resize( ui32Vars, 0 );

		std::vector<std::vector<uint32_t>> vFrontier( ui32N );
		for ( uint32_t B = 0; B < ui32N; ++B ) {
			if ( m_vBlocks[B].vPred.size() < 2 ) { continue; }
			for ( uint32_t ui32P : m_vBlocks[B].vPred ) {
				uint32_t ui32R = ui32P;
				while ( ui32R != MX_FL_NO_BLOCK && ui32R != m_vBlocks[B].ui32Idom ) {
					if ( std::find( vFrontier[ui32R].begin(), vFrontier[ui32R].end(), B ) == vFrontier[ui32R].end() ) { vFrontier[ui32R].push_back( B ); }
					if ( ui32R == 0 ) { break; }
					ui32R = m_vBlocks[ui32R].ui32Idom;
				}
			}
		}
		std::vector<std::vector<uint32_t>> vPhiVars( ui32N );
		std::unordered_set<uint64_t> sHasPhi;
		std::vector<uint32_t> vWork;
		for ( uint32_t V = 0; V < ui32Vars; ++V ) {
			if ( !vGlobal[V] || vDefSites[V].empty() ) { continue; }
			vWork = vDefSites[V];
			std::unordered_set<uint32_t> sInWork( vWork.begin(), vWork.end() );
			while ( !vWork.empty() ) {
				const uint32_t ui32D = vWork.back();
				vWork.pop_back();
				for ( uint32_t ui32Y : vFrontier[ui32D] ) {
					const uint64_t ui64K = (uint64_t( ui32Y ) << 32) | V;
					if ( sHasPhi.count( ui64K ) ) { continue; }
					sHasPhi.insert( ui64K );
					vPhiVars[ui32Y].push_back( V );
					if ( !sInWork.count( ui32Y ) ) {
						sInWork.insert( ui32Y );
						vWork.push_back( ui32Y );
					}
				}
			}
		}
		for ( uint32_t B = 0; B < ui32N; ++B ) {
			if ( vPhiVars[B].empty() ) { continue; }
			std::vector<MX_SSA_OP> vPhis;
			for ( uint32_t V : vPhiVars[B] ) {
				MX_SSA_OP soPhi;
				soPhi.oOp.ui8Opcode = CLsCode::MX_LO_MULTIEQUAL;
				soPhi.oOp.ui64Address = m_vBlocks[B].ui64Address;
				soPhi.oOp.vOut = vVarNodes[V];
				soPhi.vPhi.assign( m_vBlocks[B].vPred.size(), vVarNodes[V] );
				vPhis.push_back( soPhi );
			}
			m_vBlocks[B].vOps.insert( m_vBlocks[B].vOps.begin(), vPhis.begin(), vPhis.end() );
		}

		std::vector<std::vector<uint32_t>> vStacks( ui32Vars );
		std::vector<uint32_t> vCounter( ui32Vars, 0 );
		std::vector<std::vector<uint32_t>> vChildren( ui32N );
		for ( uint32_t B : _vOrder ) {
			if ( B != 0 && m_vBlocks[B].ui32Idom != MX_FL_NO_BLOCK ) { vChildren[m_vBlocks[B].ui32Idom].push_back( B ); }
		}
		auto fTop = [&]( uint32_t _ui32V ) -> uint32_t { return vStacks[_ui32V].empty() ? 0 : vStacks[_ui32V].back(); };
		auto fUse = [&]( CLsCode::MX_VARNODE &_vV ) {
			if ( !IsVar( _vV ) ) { return; }
			_vV.ui32Version = fTop( fVar( _vV ) );
		};
		auto fLiveSet = [&]( std::vector<CLsCode::MX_VARNODE> &_vOut ) {
			_vOut.clear();
			for ( const auto & vV : m_vObservable ) {
				CLsCode::MX_VARNODE vU = vV;
				vU.ui32Version = fTop( fVar( vV ) );
				_vOut.push_back( vU );
			}
		};
		std::vector<std::pair<uint32_t, uint8_t>> vWalk;
		std::vector<std::vector<uint32_t>> vPushed( ui32N );
		vWalk.emplace_back( 0, 0 );
		while ( !vWalk.empty() ) {
			const uint32_t ui32B = vWalk.back().first;
			if ( vWalk.back().second == 0 ) {
				vWalk.back().second = 1;
				MX_SSA_BLOCK & sbBlock = m_vBlocks[ui32B];
				for ( auto & soOp : sbBlock.vOps ) {
					if ( soOp.oOp.ui8Opcode != CLsCode::MX_LO_MULTIEQUAL ) {
						const bool bLocal = IsLocalBranch( soOp.oOp );
						for ( size_t I = 0; I < soOp.oOp.ui8Inputs; ++I ) {
							if ( I == 0 && bLocal ) { continue; }
							fUse( soOp.oOp.vIn[I] );
						}
						if ( soOp.oOp.ui8Opcode == CLsCode::MX_LO_CALL || soOp.oOp.ui8Opcode == CLsCode::MX_LO_CALLIND ) { fLiveSet( soOp.vLive ); }
					}
					if ( IsVar( soOp.oOp.vOut ) ) {
						const uint32_t ui32V = fVar( soOp.oOp.vOut );
						const uint32_t ui32Ver = ++vCounter[ui32V];
						vStacks[ui32V].push_back( ui32Ver );
						vPushed[ui32B].push_back( ui32V );
						soOp.oOp.vOut.ui32Version = ui32Ver;
					}
				}
				if ( sbBlock.bExit ) { fLiveSet( sbBlock.vExitLive ); }
				for ( uint32_t ui32S : sbBlock.vSucc ) {
					MX_SSA_BLOCK & sbSucc = m_vBlocks[ui32S];
					const size_t sJ = size_t( std::find( sbSucc.vPred.begin(), sbSucc.vPred.end(), ui32B ) - sbSucc.vPred.begin() );
					for ( auto & soOp : sbSucc.vOps ) {
						if ( soOp.oOp.ui8Opcode != CLsCode::MX_LO_MULTIEQUAL ) { break; }
						if ( sJ < soOp.vPhi.size() ) {
							CLsCode::MX_VARNODE vIn = soOp.oOp.vOut;
							vIn.ui32Version = fTop( fVar( vIn ) );
							soOp.vPhi[sJ] = vIn;
						}
					}
				}
				for ( uint32_t ui32C : vChildren[ui32B] ) { vWalk.emplace_back( ui32C, 0 ); }
			}
			else {
				for ( uint32_t ui32V : vPushed[ui32B] ) { vStacks[ui32V].pop_back(); }
				vPushed[ui32B].clear();
				vWalk.pop_back();
			}
		}
	}

	/**
	 * Determines whether an operation must be kept even if its output is unused.
	 *
	 * \param _soOp The operation.
	 * \return Returns true for operations with effects or that touch memory or I/O.
	 **/
	bool CLsFunction::Effectful( const MX_SSA_OP &_soOp ) {
		const CLsCode::MX_OP & oOp = _soOp.oOp;
		if ( CLsCode::HasEffects( oOp.ui8Opcode ) ) { return true; }
		if ( oOp.vOut.ui8Space == CLsCode::MX_LS_MEMORY || oOp.vOut.ui8Space == CLsCode::MX_LS_IO ) { return true; }
		for ( size_t I = 0; I < oOp.ui8Inputs; ++I ) {
			if ( oOp.vIn[I].ui8Space == CLsCode::MX_LS_MEMORY || oOp.vIn[I].ui8Space == CLsCode::MX_LS_IO ) { return true; }
		}
		return false;
	}

	/**
	 * Propagates constants and copies and applies identities once over the function.
	 *
	 * \return Returns true if anything changed.
	 **/
	bool CLsFunction::Propagate() {
		std::unordered_map<uint64_t, CLsCode::MX_VARNODE> mRepl;
		std::unordered_map<uint64_t, const CLsCode::MX_OP *> mDefs;
		for ( const auto & sbBlock : m_vBlocks ) {
			for ( const auto & soOp : sbBlock.vOps ) {
				if ( IsVar( soOp.oOp.vOut ) && soOp.oOp.ui8Opcode != CLsCode::MX_LO_MULTIEQUAL ) { mDefs[Key( soOp.oOp.vOut )] = &soOp.oOp; }
			}
		}
		std::unordered_map<MX_CSE_KEY, std::pair<uint32_t, CLsCode::MX_VARNODE>, MX_CSE_HASH> mCse;
		auto fResolve = [&]( CLsCode::MX_VARNODE &_vV ) -> bool {
			if ( !IsVar( _vV ) || !_vV.ui32Version ) { return false; }
			bool bChanged = false;
			for ( uint32_t I = 0; I < 64; ++I ) {
				auto aIt = mRepl.find( Key( _vV ) );
				if ( aIt == mRepl.end() ) { break; }
				_vV = aIt->second;
				bChanged = true;
				if ( !IsVar( _vV ) || !_vV.ui32Version ) { break; }
			}
			return bChanged;
		};
		auto fDef = [&]( const CLsCode::MX_VARNODE &_vV ) -> const CLsCode::MX_OP * {
			if ( !IsVar( _vV ) || !_vV.ui32Version ) { return nullptr; }
			auto aIt = mDefs.find( Key( _vV ) );
			return aIt == mDefs.end() ? nullptr : aIt->second;
		};
		auto fSafe = []( const CLsCode::MX_VARNODE &_vV ) { return _vV.ui8Space == CLsCode::MX_LS_CONSTANT || IsVar( _vV ); };
		auto fMask = []( uint64_t _ui64V, uint32_t _ui32Size ) { return _ui32Size >= 8 ? _ui64V : (_ui64V & ((1ULL << (_ui32Size * 8)) - 1)); };
		bool bAny = false;
		for ( uint32_t R = 0; R < 2; ++R ) {
			mCse.clear();
			for ( uint32_t ui32B : m_vOrder ) {
				for ( auto & soOp : m_vBlocks[ui32B].vOps ) {
					CLsCode::MX_OP & oOp = soOp.oOp;
					const bool bLocal = IsLocalBranch( oOp );
					if ( oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL ) {
						for ( auto & vV : soOp.vPhi ) { bAny = fResolve( vV ) || bAny; }
					}
					else {
						for ( size_t I = 0; I < oOp.ui8Inputs; ++I ) {
							if ( I == 0 && bLocal ) { continue; }
							bAny = fResolve( oOp.vIn[I] ) || bAny;
						}
					}
					for ( auto & vV : soOp.vLive ) { bAny = fResolve( vV ) || bAny; }
					if ( !IsVar( oOp.vOut ) || mRepl.count( Key( oOp.vOut ) ) ) { continue; }
					bool bMapped = false;
					auto fMap = [&]( const CLsCode::MX_VARNODE &_vTo ) {
						if ( _vTo == oOp.vOut || !fSafe( _vTo ) ) { return; }
						mRepl[Key( oOp.vOut )] = _vTo;
						bAny = true;
						bMapped = true;
					};
					auto fRewrite = [&]( uint8_t _ui8Op, CLsCode::MX_VARNODE _vA, CLsCode::MX_VARNODE _vB ) {
						if ( !fSafe( _vA ) || (_vB.Valid() && !fSafe( _vB )) ) { return; }
						oOp.ui8Opcode = _ui8Op;
						oOp.vIn[0] = _vA;
						oOp.ui8Inputs = 1;
						if ( _vB.Valid() ) {
							oOp.vIn[1] = _vB;
							oOp.ui8Inputs = 2;
						}
						bAny = true;
					};
					const uint32_t ui32Out = oOp.vOut.ui32Size;
					auto fK = [&]( uint64_t _ui64V ) { return CLsCode::Const( fMask( _ui64V, ui32Out ), ui32Out ); };
					switch ( oOp.ui8Opcode ) {
						case CLsCode::MX_LO_COPY : {
							if ( oOp.ui8Inputs && oOp.vIn[0].ui32Size == ui32Out ) { fMap( oOp.vIn[0] ); }
							continue;
						}
						case CLsCode::MX_LO_MULTIEQUAL : {
							CLsCode::MX_VARNODE vSame;
							bool bOne = true;
							for ( const auto & vV : soOp.vPhi ) {
								if ( vV == oOp.vOut ) { continue; }
								if ( !vSame.Valid() ) { vSame = vV; }
								else if ( vSame != vV ) {
									bOne = false;
									break;
								}
							}
							if ( bOne && vSame.Valid() ) { fMap( vSame ); }
							continue;
						}
						default : {}
					}
					if ( Effectful( soOp ) || oOp.ui8Opcode == CLsCode::MX_LO_INTRINSIC ) { continue; }
					bool bConst = oOp.ui8Inputs >= CLsCode::InputCount( oOp.ui8Opcode ) && oOp.ui8Inputs > 0;
					for ( size_t I = 0; I < oOp.ui8Inputs && bConst; ++I ) { bConst = oOp.vIn[I].ui8Space == CLsCode::MX_LS_CONSTANT && oOp.vIn[I].ui32Size <= 8; }
					if ( bConst && ui32Out <= 8 ) {
						CLsValue vIn[CLsCode::MX_LS_MAX_INPUTS], vOut;
						uint32_t ui32Sizes[CLsCode::MX_LS_MAX_INPUTS];
						for ( size_t I = 0; I < oOp.ui8Inputs; ++I ) {
							vIn[I] = CLsValue::FromU64( oOp.vIn[I].ui64Offset );
							ui32Sizes[I] = oOp.vIn[I].ui32Size;
						}
						if ( CLsValue::Evaluate( oOp.ui8Opcode, vIn, ui32Sizes, oOp.ui8Inputs, ui32Out, vOut ) ) {
							const CLsCode::MX_VARNODE vK = CLsCode::Const( vOut.Low(), ui32Out );
							oOp.ui8Opcode = CLsCode::MX_LO_COPY;
							oOp.vIn[0] = vK;
							oOp.ui8Inputs = 1;
							fMap( vK );
						}
						continue;
					}
					if ( ui32Out <= 8 ) { Identities( oOp, fDef, fMap, fRewrite, fK ); }
					if ( bMapped ) { continue; }
					MX_CSE_KEY ckKey;
					if ( !CseKey( oOp, ckKey ) ) { continue; }
					auto aIt = mCse.find( ckKey );
					if ( aIt != mCse.end() && Dominates( aIt->second.first, ui32B ) ) {
						fMap( aIt->second.second );
						continue;
					}
					mCse[ckKey] = { ui32B, oOp.vOut };
				}
			}
		}
		return bAny;
	}

	/**
	 * Removes operations whose results are never observed.
	 *
	 * \return Returns true if anything was removed.
	 **/
	bool CLsFunction::RemoveDead() {
		std::unordered_map<uint64_t, std::pair<uint32_t, uint32_t>> mDefs;
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			for ( uint32_t I = 0; I < uint32_t( m_vBlocks[B].vOps.size() ); ++I ) {
				const CLsCode::MX_VARNODE & vOut = m_vBlocks[B].vOps[I].oOp.vOut;
				if ( IsVar( vOut ) ) { mDefs[Key( vOut )] = { B, I }; }
			}
		}
		std::vector<std::vector<uint8_t>> vLive( m_vBlocks.size() );
		std::vector<std::pair<uint32_t, uint32_t>> vWork;
		auto fMark = [&]( const CLsCode::MX_VARNODE &_vV ) {
			if ( !IsVar( _vV ) || !_vV.ui32Version ) { return; }
			auto aIt = mDefs.find( Key( _vV ) );
			if ( aIt == mDefs.end() ) { return; }
			uint8_t & ui8L = vLive[aIt->second.first][aIt->second.second];
			if ( !ui8L ) {
				ui8L = 1;
				vWork.push_back( aIt->second );
			}
		};
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			vLive[B].assign( m_vBlocks[B].vOps.size(), 0 );
		}
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			for ( uint32_t I = 0; I < uint32_t( m_vBlocks[B].vOps.size() ); ++I ) {
				if ( Effectful( m_vBlocks[B].vOps[I] ) && !vLive[B][I] ) {
					vLive[B][I] = 1;
					vWork.emplace_back( B, I );
				}
			}
			for ( const auto & vV : m_vBlocks[B].vExitLive ) { fMark( vV ); }
		}
		std::vector<CLsCode::MX_VARNODE *> vIn;
		while ( !vWork.empty() ) {
			const std::pair<uint32_t, uint32_t> pOp = vWork.back();
			vWork.pop_back();
			MX_SSA_OP & soOp = m_vBlocks[pOp.first].vOps[pOp.second];
			Inputs( soOp, vIn );
			const bool bLocal = IsLocalBranch( soOp.oOp );
			for ( size_t I = 0; I < vIn.size(); ++I ) {
				if ( I == 0 && bLocal ) { continue; }
				fMark( (*vIn[I]) );
			}
			for ( const auto & vV : soOp.vLive ) { fMark( vV ); }
		}
		bool bRemoved = false;
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			std::vector<MX_SSA_OP> & vOps = m_vBlocks[B].vOps;
			size_t sOut = 0;
			for ( size_t I = 0; I < vOps.size(); ++I ) {
				if ( !vLive[B][I] ) {
					bRemoved = true;
					continue;
				}
				if ( sOut != I ) { vOps[sOut] = std::move( vOps[I] ); }
				++sOut;
			}
			vOps.resize( sOut );
		}
		return bRemoved;
	}

	/**
	 * Simplifies the function.
	 **/
	void CLsFunction::Simplify() {
		try {
			for ( uint32_t P = 0; P < MX_FL_MAX_PASSES; ++P ) {
				++m_sStats.sPasses;
				const bool bProp = Propagate();
				const bool bDead = RemoveDead();
				if ( !bProp && !bDead ) { break; }
			}
		}
		catch ( ... ) {}
		m_sStats.sOpsFinal = 0;
		m_sStats.sPhis = 0;
		for ( const auto & sbBlock : m_vBlocks ) {
			m_sStats.sOpsFinal += sbBlock.vOps.size();
			for ( const auto & soOp : sbBlock.vOps ) { m_sStats.sPhis += soOp.oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL; }
		}
	}

	/**
	 * Checks the rules of SSA form (each version written once, every use reached by its definition, one MULTIEQUAL input per predecessor).
	 *
	 * \param _pwsError Receives a description of the first problem, or nullptr.
	 * \return Returns true if the function is in valid SSA form.
	 **/
	bool CLsFunction::Verify( std::wstring * _pwsError ) const {
		auto fFail = [&]( uint64_t _ui64Address, uint32_t _ui32Code ) {
			if ( _pwsError ) {
				_pwsError->clear();
				CLsPrinter::Hex( (*_pwsError), _ui64Address );
				_pwsError->push_back( L' ' );
				_pwsError->push_back( L'#' );
				(*_pwsError) += std::to_wstring( _ui32Code );
			}
			return false;
		};
		std::unordered_map<uint64_t, std::pair<uint32_t, uint32_t>> mDefs;
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			for ( uint32_t I = 0; I < uint32_t( m_vBlocks[B].vOps.size() ); ++I ) {
				const MX_SSA_OP & soOp = m_vBlocks[B].vOps[I];
				if ( soOp.oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL && soOp.vPhi.size() != m_vBlocks[B].vPred.size() ) { return fFail( soOp.oOp.ui64Address, 1 ); }
				if ( !IsVar( soOp.oOp.vOut ) ) { continue; }
				if ( !soOp.oOp.vOut.ui32Version ) { return fFail( soOp.oOp.ui64Address, 2 ); }
				if ( !mDefs.emplace( Key( soOp.oOp.vOut ), std::make_pair( B, I ) ).second ) { return fFail( soOp.oOp.ui64Address, 3 ); }
			}
		}
		auto fDominates = [&]( uint32_t _ui32A, uint32_t _ui32B ) {
			for ( uint32_t ui32Steps = 0; ui32Steps < m_vBlocks.size() + 1; ++ui32Steps ) {
				if ( _ui32B == _ui32A ) { return true; }
				if ( _ui32B == 0 || _ui32B == MX_FL_NO_BLOCK ) { return false; }
				_ui32B = m_vBlocks[_ui32B].ui32Idom;
			}
			return false;
		};
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			for ( uint32_t I = 0; I < uint32_t( m_vBlocks[B].vOps.size() ); ++I ) {
				const MX_SSA_OP & soOp = m_vBlocks[B].vOps[I];
				const bool bLocal = IsLocalBranch( soOp.oOp );
				auto fCheck = [&]( const CLsCode::MX_VARNODE &_vV, uint32_t _ui32Block, uint32_t _ui32Index ) {
					if ( !IsVar( _vV ) || !_vV.ui32Version ) { return true; }
					auto aIt = mDefs.find( Key( _vV ) );
					if ( aIt == mDefs.end() ) { return false; }
					if ( aIt->second.first == _ui32Block ) { return aIt->second.second < _ui32Index; }
					return fDominates( aIt->second.first, _ui32Block );
				};
				if ( soOp.oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL ) {
					for ( size_t J = 0; J < soOp.vPhi.size(); ++J ) {
						const uint32_t ui32P = m_vBlocks[B].vPred[J];
						if ( !fCheck( soOp.vPhi[J], ui32P, uint32_t( m_vBlocks[ui32P].vOps.size() ) ) ) { return fFail( soOp.oOp.ui64Address, 4 ); }
					}
					continue;
				}
				for ( size_t J = 0; J < soOp.oOp.ui8Inputs; ++J ) {
					if ( J == 0 && bLocal ) { continue; }
					if ( !fCheck( soOp.oOp.vIn[J], B, I ) ) { return fFail( soOp.oOp.ui64Address, 5 ); }
				}
				for ( const auto & vV : soOp.vLive ) {
					if ( !fCheck( vV, B, I ) ) { return fFail( soOp.oOp.ui64Address, 6 ); }
				}
			}
			for ( const auto & vV : m_vBlocks[B].vExitLive ) {
				if ( IsVar( vV ) && vV.ui32Version ) {
					auto aIt = mDefs.find( Key( vV ) );
					if ( aIt == mDefs.end() || !fDominates( aIt->second.first, B ) ) { return fFail( m_vBlocks[B].ui64Address, 7 ); }
				}
			}
		}
		return true;
	}

	/**
	 * Writes the function as text.
	 *
	 * \param _vLines Receives the lines.
	 **/
	void CLsFunction::Print( std::vector<std::wstring> &_vLines ) const {
		_vLines.clear();
		for ( uint32_t B = 0; B < uint32_t( m_vBlocks.size() ); ++B ) {
			const MX_SSA_BLOCK & sbBlock = m_vBlocks[B];
			if ( sbBlock.vOps.empty() && sbBlock.vPred.empty() && B ) { continue; }
			std::wstring wsHead( 1, L'B' );
			wsHead += std::to_wstring( B );
			wsHead.push_back( L' ' );
			wsHead.push_back( L'@' );
			CLsPrinter::Hex( wsHead, sbBlock.ui64Address );
			if ( !sbBlock.vPred.empty() ) {
				wsHead.push_back( L' ' );
				wsHead.push_back( wchar_t( 0x2190 ) );
				for ( size_t I = 0; I < sbBlock.vPred.size(); ++I ) {
					wsHead.push_back( I ? L',' : L' ' );
					wsHead.push_back( L'B' );
					wsHead += std::to_wstring( sbBlock.vPred[I] );
				}
			}
			if ( !sbBlock.vSucc.empty() ) {
				wsHead.push_back( L' ' );
				wsHead.push_back( wchar_t( 0x2192 ) );
				for ( size_t I = 0; I < sbBlock.vSucc.size(); ++I ) {
					wsHead.push_back( I ? L',' : L' ' );
					wsHead.push_back( L'B' );
					wsHead += std::to_wstring( sbBlock.vSucc[I] );
				}
			}
			_vLines.push_back( wsHead );
			for ( const auto & soOp : sbBlock.vOps ) {
				std::wstring wsLine( 2, L' ' );
				if ( soOp.oOp.ui8Opcode == CLsCode::MX_LO_MULTIEQUAL ) {
					CLsCode::MX_OP oShow = soOp.oOp;
					oShow.ui8Inputs = 0;
					for ( const auto & vV : soOp.vPhi ) {
						if ( oShow.ui8Inputs < CLsCode::MX_LS_MAX_INPUTS ) { oShow.vIn[oShow.ui8Inputs++] = vV; }
					}
					CLsPrinter::Op( oShow, m_pllLifter, wsLine );
					if ( soOp.vPhi.size() > CLsCode::MX_LS_MAX_INPUTS ) { wsLine.push_back( wchar_t( 0x2026 ) ); }
				}
				else if ( IsLocalBranch( soOp.oOp ) && soOp.oOp.vIn[0].ui64Offset != MX_FL_NO_BLOCK ) { CLsPrinter::BlockBranch( soOp.oOp, uint32_t( soOp.oOp.vIn[0].ui64Offset ), m_pllLifter, wsLine ); }
				else { CLsPrinter::Op( soOp.oOp, m_pllLifter, wsLine ); }
				_vLines.push_back( wsLine );
			}
		}
	}

}	// namespace mx
