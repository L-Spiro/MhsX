#pragma once

#include "../MXMhsX.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmTypes.h"

#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CAssemblerBase
	 * \brief The base of assemblers.  Assembling a line gives every encoding of it (OllyDbg Assemble() with each attempt), each with a
	 *	mask so that encodings with wildcards can be used to search memory.  Each instance is independent and Assemble() keeps no
	 *	state, so one instance can assemble on many threads.
	 **/
	class CAssemblerBase {
	public :
		CAssemblerBase();
		virtual ~CAssemblerBase();


		// == Functions.
		/**
		 * Gets the instruction set.
		 *
		 * \return Returns an MX_DIS_ARCHITECTURE value.
		 **/
		virtual uint32_t											Architecture() const = 0;

		/**
		 * Determines whether a syntax is supported.
		 *
		 * \param _ui32Syntax The syntax (MX_DIS_SYNTAX).
		 * \return Returns true if Assemble() can read the syntax.
		 **/
		virtual bool												SupportsSyntax( uint32_t _ui32Syntax ) const = 0;

		/**
		 * Assembles one instruction.
		 *
		 * \param _wsText The instruction.
		 * \param _dcContext Where (MX_DIS_CONTEXT::ui64Address) and in which mode to assemble.
		 * \param _daoOptions The options.
		 * \param _pdsSymbols Addresses of names, or nullptr.
		 * \param _vModels Receives the encodings, the preferred one first.
		 * \param _daeError Receives the error, if any.
		 * \return Returns true if at least one encoding was made.
		 **/
		virtual bool												Assemble( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			std::vector<MX_DIS_ASM_MODEL> &_vModels, MX_DIS_ASM_ERROR &_daeError ) const = 0;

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
		bool														AssembleBest( const std::wstring &_wsText, const MX_DIS_CONTEXT &_dcContext, const MX_DIS_ASM_OPTIONS &_daoOptions, const CDisasmSymbols * _pdsSymbols,
			MX_DIS_ASM_MODEL &_damModel, MX_DIS_ASM_ERROR &_daeError ) const;

		/**
		 * Picks one encoding: the one whose constant size matches a requested size, or else the preferred one, or else the shortest.
		 *
		 * \param _vModels The encodings.
		 * \param _ui8ConstantSize The preferred size of constants, in bytes, or 0.
		 * \return Returns the index of the encoding, or SIZE_MAX if there are none.
		 **/
		static size_t												PickBest( const std::vector<MX_DIS_ASM_MODEL> &_vModels, uint8_t _ui8ConstantSize );

		/**
		 * Determines whether bytes match an encoding, comparing only the bits set in its mask.
		 *
		 * \param _damModel The encoding.
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes available.
		 * \return Returns true if the bytes match.
		 **/
		static bool													Matches( const MX_DIS_ASM_MODEL &_damModel, const uint8_t * _pui8Bytes, size_t _sSize );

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
		static size_t												Search( const std::vector<MX_DIS_ASM_MODEL> &_vModels, const uint8_t * _pui8Bytes, size_t _sSize, size_t _sStart, size_t &_sModel );
	};

}	// namespace mx
