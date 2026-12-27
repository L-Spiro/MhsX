#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmTypes.h"


namespace mx {

	/**
	 * Class CDisasmMemory
	 * \brief Gives disassemblers access to memory (a process, emulated memory, a file, or a buffer).
	 **/
	class CDisasmMemory {
	public :
		virtual ~CDisasmMemory() {}


		// == Functions.
		/**
		 * Reads memory.
		 *
		 * \param _ui64Address The address of the first byte.
		 * \param _pvDst Receives the bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes read from the start (fewer than _sSize at the end of readable memory).
		 **/
		virtual size_t												Read( uint64_t _ui64Address, void * _pvDst, size_t _sSize ) const = 0;

		/**
		 * Determines whether an address holds code, as far as is known (for the analysis of switch tables and padding).
		 *
		 * \param _ui64Address The address.
		 * \return Returns MX_DCR_TRUE, MX_DCR_FALSE, or MX_DCR_UNKNOWN.
		 **/
		virtual uint8_t												IsCode( uint64_t /*_ui64Address*/ ) const { return MX_DCR_UNKNOWN; }
	};


	/**
	 * Class CDisasmSymbols
	 * \brief Gives formatters and assemblers names for addresses (OllyDbg Decodeaddress()) and addresses for names.
	 **/
	class CDisasmSymbols {
	public :
		virtual ~CDisasmSymbols() {}


		// == Functions.
		/**
		 * Gets the symbol nearest at or before an address.
		 *
		 * \param _ui64Address The address.
		 * \param _swsName Receives the name of the symbol.
		 * \param _i64Offset Receives the distance from the symbol to the address.
		 * \return Returns true if a symbol was found.
		 **/
		virtual bool												AddressToSymbol( uint64_t _ui64Address, CSecureWString &_swsName, int64_t &_i64Offset ) const = 0;

		/**
		 * Gets a comment for an address (such as the name of an imported function or a string it points to).
		 *
		 * \param _ui64Address The address.
		 * \param _swsComment Receives the comment.
		 * \return Returns true if there is a comment.
		 **/
		virtual bool												AddressComment( uint64_t /*_ui64Address*/, CSecureWString &/*_swsComment*/ ) const { return false; }

		/**
		 * Gets the address of a symbol.
		 *
		 * \param _swsName The name of the symbol.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the symbol was found.
		 **/
		virtual bool												SymbolToAddress( const CSecureWString &/*_swsName*/, uint64_t &/*_ui64Address*/ ) const { return false; }
	};

}	// namespace mx
