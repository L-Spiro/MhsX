#include "MXAssemblerBase.h"

#include <algorithm>


namespace mx {

	CAssemblerBase::CAssemblerBase() {
	}
	CAssemblerBase::~CAssemblerBase() {
	}

	// == Functions.
	/**
	 * Assembles one instruction and picks one encoding: the one whose constant size matches MX_DIS_ASM_OPTIONS::ui8ConstantSize
	 *	(when it is not 0), or else the preferred one, or else the shortest.
	 *
	 * \param _wsText The instruction.
	 * \param _dcContext Where and in which mode to assemble.
	 * \param _daoOptions The options.
	 * \param _pdsSymbols Addresses of names, or nullptr.
	 * \param _damModel Receives the encoding.
	 * \param _daeError Receives the error, if any.
	 * \return Returns true if an encoding was made.
	 **/
	bool CAssemblerBase::AssembleBest( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
		MX_DIS_ASM_MODEL &_damModel, MX_DIS_ASM_ERROR &_daeError ) const {
		_daeError = MX_DIS_ASM_ERROR();
		try {
			std::vector<MX_DIS_ASM_MODEL> vModels;
			if ( !Assemble( _wsText, _dcContext, _daoOptions, _pdsSymbols, vModels, _daeError ) ) { return false; }
			const size_t sIdx = PickBest( vModels, _daoOptions.ui8ConstantSize );
			if ( sIdx >= vModels.size() ) {
				if ( _daeError.ui32Code == MX_DAE_NONE ) { _daeError.ui32Code = MX_DAE_INTERNAL; }
				return false;
			}
			_damModel = vModels[sIdx];
			return true;
		}
		catch ( ... ) {
			_daeError.ui32Code = MX_DAE_INTERNAL;
			return false;
		}
	}

	/**
	 * Picks one encoding: the one whose constant size matches a requested size, or else the preferred one, or else the shortest.
	 *
	 * \param _vModels The encodings.
	 * \param _ui8ConstantSize The preferred size of constants, in bytes, or 0.
	 * \return Returns the index of the encoding, or SIZE_MAX if there are none.
	 **/
	size_t CAssemblerBase::PickBest( const std::vector<MX_DIS_ASM_MODEL> &_vModels, uint8_t _ui8ConstantSize ) {
		if ( _vModels.empty() ) { return SIZE_MAX; }
		if ( _ui8ConstantSize ) {
			for ( size_t I = 0; I < _vModels.size(); ++I ) {
				if ( _vModels[I].ui8ConstantSize == _ui8ConstantSize ) { return I; }
			}
		}
		for ( size_t I = 0; I < _vModels.size(); ++I ) {
			if ( _vModels[I].ui32Flags & MX_DAF_PREFERRED ) { return I; }
		}
		size_t sBest = 0;
		for ( size_t I = 1; I < _vModels.size(); ++I ) {
			if ( _vModels[I].ui8Size < _vModels[sBest].ui8Size ) { sBest = I; }
		}
		return sBest;
	}

	/**
	 * Determines whether bytes match an encoding, comparing only the bits set in its mask.
	 *
	 * \param _damModel The encoding.
	 * \param _pui8Bytes The bytes.
	 * \param _sSize The number of bytes available.
	 * \return Returns true if the bytes match.
	 **/
	bool CAssemblerBase::Matches( const MX_DIS_ASM_MODEL &_damModel, const uint8_t * _pui8Bytes, size_t _sSize ) {
		const size_t sLen = std::min<size_t>( _damModel.ui8Size, MX_DL_MAX_BYTES );
		if ( !_pui8Bytes || !sLen || _sSize < sLen ) { return false; }
		for ( size_t I = 0; I < sLen; ++I ) {
			if ( (_pui8Bytes[I] ^ _damModel.ui8Code[I]) & _damModel.ui8Mask[I] ) { return false; }
		}
		return true;
	}

	/**
	 * Finds the first place in a block where any of a set of encodings matches.
	 *
	 * \param _vModels The encodings.
	 * \param _pui8Bytes The block.
	 * \param _sSize The size of the block.
	 * \param _sStart The offset at which to start.
	 * \param _sModel Receives the index of the encoding that matched.
	 * \return Returns the offset of the match, or SIZE_MAX if there is none.
	 **/
	size_t CAssemblerBase::Search( const std::vector<MX_DIS_ASM_MODEL> &_vModels, const uint8_t * _pui8Bytes, size_t _sSize, size_t _sStart, size_t &_sModel ) {
		_sModel = SIZE_MAX;
		if ( !_pui8Bytes || _vModels.empty() ) { return SIZE_MAX; }
		for ( size_t I = _sStart; I < _sSize; ++I ) {
			for ( size_t J = 0; J < _vModels.size(); ++J ) {
				if ( Matches( _vModels[J], _pui8Bytes + I, _sSize - I ) ) {
					_sModel = J;
					return I;
				}
			}
		}
		return SIZE_MAX;
	}

}	// namespace mx
