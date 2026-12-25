#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Class CInflate
	 * \brief Decompresses DEFLATE (RFC 1951) data, with bounds checks on every read and write.
	 **/
	class CInflate {
	public :
		// == Enumerations.
		/** Results. */
		enum MX_RESULT : uint32_t {
			MX_R_OK,													/**< The data was decompressed. */
			MX_R_TRUNCATED,												/**< The input ended before the final block. */
			MX_R_INVALID,												/**< The data is not valid DEFLATE data. */
			MX_R_TOO_LARGE,												/**< The output would exceed the limit. */
		};


		// == Functions.
		/**
		 * Decompresses raw DEFLATE data.
		 *
		 * \param _pui8Src The compressed data.
		 * \param _sSrcLen The number of compressed bytes.
		 * \param _vDst Receives the decompressed data.
		 * \param _sMaxOut The most bytes to produce.
		 * \param _psConsumed If not nullptr, receives the number of input bytes used.
		 * \return Returns the result (MX_RESULT).
		 **/
		static uint32_t													Inflate( const uint8_t * _pui8Src, size_t _sSrcLen, std::vector<uint8_t> &_vDst, size_t _sMaxOut, size_t * _psConsumed = nullptr );


	protected :
		// == Types.
		/** A canonical Huffman decoding table. */
		struct MX_HUFFMAN {
			uint16_t													ui16Count[16] = {};							/**< The number of codes of each length. */
			uint16_t													ui16Symbol[320] = {};						/**< The symbols ordered by code. */
		};

		/** The decoder state. */
		struct MX_STATE {
			const uint8_t *												pui8Src = nullptr;							/**< The input. */
			size_t														sSrcLen = 0;								/**< The input size. */
			size_t														sPos = 0;									/**< The next input byte. */
			uint32_t													ui32Bits = 0;								/**< Buffered bits. */
			uint32_t													ui32BitCount = 0;							/**< The number of buffered bits. */
			bool														bEnd = false;								/**< True if the input ran out. */
			std::vector<uint8_t> *										pvDst = nullptr;							/**< The output. */
			size_t														sMaxOut = 0;								/**< The output limit. */
		};


		// == Functions.
		/**
		 * Reads bits.
		 *
		 * \param _sState The state.
		 * \param _ui32Count The number of bits (at most 16).
		 * \return Returns the bits, least significant first.
		 **/
		static uint32_t													Bits( MX_STATE &_sState, uint32_t _ui32Count );

		/**
		 * Builds a decoding table.
		 *
		 * \param _hTable Receives the table.
		 * \param _pui8Lengths The code lengths.
		 * \param _ui32Count The number of symbols.
		 * \return Returns true if the code is not over-subscribed.
		 **/
		static bool														Build( MX_HUFFMAN &_hTable, const uint8_t * _pui8Lengths, uint32_t _ui32Count );

		/**
		 * Decodes one symbol.
		 *
		 * \param _sState The state.
		 * \param _hTable The table.
		 * \return Returns the symbol, or -1 on error.
		 **/
		static int32_t													Decode( MX_STATE &_sState, const MX_HUFFMAN &_hTable );

		/**
		 * Decodes the symbols of a compressed block.
		 *
		 * \param _sState The state.
		 * \param _hLength The literal/length table.
		 * \param _hDistance The distance table.
		 * \return Returns the result (MX_RESULT).
		 **/
		static uint32_t													Codes( MX_STATE &_sState, const MX_HUFFMAN &_hLength, const MX_HUFFMAN &_hDistance );
	};

}	// namespace mx
