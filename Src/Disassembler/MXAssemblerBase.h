#pragma once

#include "../MXMhsX.h"
#include "MXDisasmInterfaces.h"
#include "MXDisasmTypes.h"

#include <algorithm>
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


		// == Enumerations.
		/** How numbers are written. */
		enum MX_NUMBER_SYNTAX : uint8_t {
			MX_NS_INTEL,																			/**< Numbers without a mark are hexadecimal; 0x, $, and a trailing h mark hexadecimal, and # and a trailing . mark decimal. */
			MX_NS_MOS,																				/**< Numbers without a mark are decimal; $ and 0x mark hexadecimal, and % marks binary. */
		};


		// == Types.
		/** A register multiplied by a scale, part of an MX_VALUE. */
		struct MX_TERM {
			uint32_t												ui32Register = MX_DV_NO_REGISTER;	/**< The register. */
			int64_t													i64Scale = 0;		/**< The scale. */
		};

		/** The value of an expression: a constant plus up to two registers, each times a scale. */
		struct MX_VALUE {
			int64_t													i64Constant = 0;	/**< The constant part. */
			MX_TERM													tTerms[2];			/**< The registers. */
			uint8_t													ui8Terms = 0;		/**< The number of registers. */
			uint8_t													ui8Digits = 0;		/**< The digits of the number, if the expression is one hexadecimal number, else 0. */
			bool													bSymbol = false;	/**< True if a symbol or the current address was used. */
		};

		/**
		 * Class CParser
		 * \brief Reads assembly text: words, punctuation, and expressions whose names are symbols, registers, or the current address.
		 **/
		class CParser {
		public :
			CParser( const std::wstring &_wsText, uint8_t _ui8Syntax, const CDisasmSymbols * _pdsSymbols, uint64_t _ui64Address, const CAssemblerBase * _pabOwner );


			// == Functions.
			/**
			 * Skips spaces and tabs.
			 **/
			void													SkipSpaces();

			/**
			 * Determines whether only spaces (or a ; comment) remain.
			 *
			 * \return Returns true at the end of the text.
			 **/
			bool													End();

			/**
			 * Gets the next character without consuming it, after spaces.
			 *
			 * \return Returns the character, or 0 at the end.
			 **/
			wchar_t													Peek();

			/**
			 * Gets a character at a distance from the current position, without skipping spaces.
			 *
			 * \param _sDistance The distance.
			 * \return Returns the character, or 0 past the end.
			 **/
			wchar_t													PeekAt( size_t _sDistance ) const;

			/**
			 * Consumes a character if it is next (after spaces).
			 *
			 * \param _wcChar The character.
			 * \return Returns true if the character was consumed.
			 **/
			bool													Take( wchar_t _wcChar );

			/**
			 * Reads a word (letters, digits, _, ., @, and ?, starting with anything but a digit).
			 *
			 * \param _wsLower Receives the word in lower case.
			 * \param _sStart Receives the position of the word.
			 * \return Returns true if a word was read.
			 **/
			bool													Word( std::wstring &_wsLower, size_t &_sStart );

			/**
			 * Gets the next word without consuming it.
			 *
			 * \param _wsLower Receives the word in lower case.
			 * \return Returns true if a word is next.
			 **/
			bool													PeekWord( std::wstring &_wsLower );

			/**
			 * Reads an expression.
			 *
			 * \param _vValue Receives the value.
			 * \param _bRegisters If true, registers may be used (added and multiplied by constants).
			 * \return Returns true if an expression was read.  On failure, Error() tells why.
			 **/
			bool													Expression( MX_VALUE &_vValue, bool _bRegisters );

			/**
			 * Records an error (unless one was recorded already).
			 *
			 * \param _ui32Code The MX_DIS_ASM_ERRORS code.
			 * \param _sStart The first character of the error.
			 * \param _sEnd One past the last character of the error.
			 * \return Returns false.
			 **/
			bool													Fail( uint32_t _ui32Code, size_t _sStart, size_t _sEnd );

			/**
			 * Gets the position.
			 *
			 * \return Returns the index of the next character.
			 **/
			inline size_t											Pos() const { return m_sPos; }

			/**
			 * Sets the position.
			 *
			 * \param _sPos The index of the next character.
			 **/
			inline void												SetPos( size_t _sPos ) { m_sPos = std::min( _sPos, m_wsText.size() ); }

			/**
			 * Gets the text.
			 *
			 * \return Returns the text.
			 **/
			inline const std::wstring &								Text() const { return m_wsText; }

			/**
			 * Gets the error.
			 *
			 * \return Returns the first error recorded.
			 **/
			inline const MX_DIS_ASM_ERROR &							Error() const { return m_daeError; }

			/**
			 * Gets the address the instruction is assembled at.
			 *
			 * \return Returns the address.
			 **/
			inline uint64_t											Address() const { return m_ui64Address; }


		protected :
			// == Members.
			/** The text. */
			const std::wstring &									m_wsText;
			/** The symbols, or nullptr. */
			const CDisasmSymbols *									m_pdsSymbols;
			/** The assembler (for register names). */
			const CAssemblerBase *									m_pabOwner;
			/** The address of the instruction. */
			uint64_t												m_ui64Address;
			/** The position. */
			size_t													m_sPos = 0;
			/** The first error. */
			MX_DIS_ASM_ERROR										m_daeError;
			/** The MX_NUMBER_SYNTAX. */
			uint8_t													m_ui8Syntax;
			/** True if registers may be used in the expression being read. */
			bool													m_bRegisters = false;


			// == Functions.
			/**
			 * Reads a sum (+, -, |, ^).
			 *
			 * \param _vValue Receives the value.
			 * \return Returns true if the sum was read.
			 **/
			bool													Sum( MX_VALUE &_vValue );

			/**
			 * Reads a shift (<<, >>).
			 *
			 * \param _vValue Receives the value.
			 * \return Returns true if the shift was read.
			 **/
			bool													Shift( MX_VALUE &_vValue );

			/**
			 * Reads a product (*, /, %, &).
			 *
			 * \param _vValue Receives the value.
			 * \return Returns true if the product was read.
			 **/
			bool													Product( MX_VALUE &_vValue );

			/**
			 * Reads a unary expression (-, +, ~, and for MOS < and >).
			 *
			 * \param _vValue Receives the value.
			 * \return Returns true if the expression was read.
			 **/
			bool													Unary( MX_VALUE &_vValue );

			/**
			 * Reads a number, name, character, or parenthesized expression.
			 *
			 * \param _vValue Receives the value.
			 * \return Returns true if the expression was read.
			 **/
			bool													Primary( MX_VALUE &_vValue );

			/**
			 * Reads a run of digits in a base.
			 *
			 * \param _ui32Base The base.
			 * \param _ui64Value Receives the value.
			 * \param _ui8Digits Receives the number of digits.
			 * \return Returns true if at least one digit was read and the value did not overflow.
			 **/
			bool													Digits( uint32_t _ui32Base, uint64_t &_ui64Value, uint8_t &_ui8Digits );

			/**
			 * Adds or subtracts one value to or from another.
			 *
			 * \param _vDst The value to change.
			 * \param _vSrc The value to add.
			 * \param _bSubtract If true, _vSrc is subtracted.
			 * \param _sStart The position of the expression, for errors.
			 * \return Returns false if more than two registers would result.
			 **/
			bool													Add( MX_VALUE &_vDst, const MX_VALUE &_vSrc, bool _bSubtract, size_t _sStart );
		};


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
		 * Gets the bytes of the instruction that does nothing, for filling.
		 *
		 * \param _sSize The number of bytes to fill.
		 * \param _dcContext Where and in which mode.
		 * \param _vBytes Receives the bytes (instructions that together are exactly _sSize bytes long).
		 * \return Returns true if the space can be filled exactly.
		 **/
		virtual bool												Filler( size_t _sSize, const MX_DIS_CONTEXT &_dcContext, std::vector<uint8_t> &_vBytes ) const = 0;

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

		/**
		 * Sorts encodings so that the preferred one is first, then the rest from shortest to longest, and removes encodings with the
		 *	same bytes.
		 *
		 * \param _vModels The encodings.
		 **/
		static void													SortModels( std::vector<MX_DIS_ASM_MODEL> &_vModels );

		/**
		 * Determines whether a value fits in a number of bits, as a signed or an unsigned number.
		 *
		 * \param _ui64Value The value (a 64-bit two's-complement number).
		 * \param _ui32Bits The bits.
		 * \return Returns true if the value fits.
		 **/
		static bool													Fits( uint64_t _ui64Value, uint32_t _ui32Bits );

		/**
		 * Gets a mask of the low bits of a value.
		 *
		 * \param _ui32Bits The number of bits.
		 * \return Returns the mask.
		 **/
		static inline uint64_t										Mask( uint32_t _ui32Bits ) { return (_ui32Bits >= 64) ? ~0ULL : ((1ULL << _ui32Bits) - 1ULL); }

		/**
		 * Converts text to lower case (ASCII letters only).
		 *
		 * \param _wsText The text.
		 * \return Returns the text in lower case.
		 **/
		static std::wstring											Lower( const std::wstring &_wsText );


	protected :
		// == Functions.
		/**
		 * Reads a register name.  The parser is positioned after the name, so names with more parts (x86 ST(1)) can read the rest.
		 *
		 * \param _pParser The parser.
		 * \param _wsLower The name, in lower case.
		 * \param _ui32Register Receives the register.
		 * \return Returns true if the name is a register.
		 **/
		virtual bool												ReadRegister( CParser &/*_pParser*/, const std::wstring &/*_wsLower*/, uint32_t &/*_ui32Register*/ ) const { return false; }
	};

}	// namespace mx
