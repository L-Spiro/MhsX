#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmDocument.h"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmExport
	 * \brief Writes the work done on a space as assembly source (.asm), a listing (.lst), a map of names (.map), a C header, or
	 *	a script that gives IDA or Ghidra the same functions, names, comments, and data.
	 *
	 * Description: The text is UTF-8 and is handed to a sink in pieces, so that a caller can write it to a file (or anywhere else)
	 *	without holding all of it.  Assembly source is the listing without addresses and bytes, with the comment character,
	 *	origin, and equates of the instruction set's usual assembler; names that no exported line defines (hardware registers,
	 *	addresses outside the space) become equates.  A map lists the segments and the names by segment and offset (as IDA and
	 *	the Microsoft linker write it).  A C header gives the address of every name, typed accessors for defined data, and the
	 *	user's enumerations.  The scripts have a DELTA to add to every address, for a file loaded at another address.
	 */
	class CDisasmExport {
	public :
		// == Enumerations.
		/** The formats. */
		enum MX_FORMATS : uint8_t {
			MX_EF_ASM,																				/**< Assembly source. */
			MX_EF_LST,																				/**< A listing with addresses and bytes. */
			MX_EF_MAP,																				/**< A map of the segments and names. */
			MX_EF_HEADER,																			/**< A C header. */
			MX_EF_IDC,																				/**< An IDC script for IDA. */
			MX_EF_PYTHON,																			/**< A Python script for IDA and Ghidra. */
			MX_EF_TOTAL,																			/**< The number of formats. */
		};


		// == Types.
		/** What to write. */
		struct MX_OPTIONS {
			uint64_t												ui64First = 0;		/**< The first address to write (with ui64End). */
			uint64_t												ui64End = 0;		/**< One past the last address to write (0 for the whole space). */
			uint8_t													ui8Format = MX_EF_ASM;	/**< MX_FORMATS. */
			bool													bCrLf = true;		/**< End lines with CR LF (otherwise LF). */
			bool													bAutoComments = true;	/**< Write the comments the analysis makes (not only the user's) in .asm and .lst files. */
		};

		/** Receives UTF-8 text; returns false to stop. */
		using MX_SINK = std::function<bool( const std::string & )>;


		// == Functions.
		/**
		 * Writes the space being viewed.
		 *
		 * \param _ddDoc The document.
		 * \param _oOptions What to write.
		 * \param _sSink Receives the text.
		 * \return Returns false if nothing could be written, memory ran out, or the sink stopped.
		 **/
		static bool													Write( const CDisasmDocument &_ddDoc, const MX_OPTIONS &_oOptions, const MX_SINK &_sSink );

		/**
		 * Gets the usual file extension of a format (without the dot).
		 *
		 * \param _ui8Format The MX_FORMATS value.
		 * \return Returns the extension.
		 **/
		static CSecureWString										Extension( uint8_t _ui8Format );

		/**
		 * Converts text to UTF-8.
		 *
		 * \param _wsText The text (UTF-16 or UTF-32, as wchar_t is).
		 * \return Returns the UTF-8 text.
		 **/
		static std::string											ToUtf8( const std::wstring &_wsText );

		/**
		 * Makes a C identifier from a name (other characters become _, and a name that starts with a digit gets a _ in front).
		 *
		 * \param _wsName The name.
		 * \return Returns the identifier.
		 **/
		static std::wstring											Identifier( const std::wstring &_wsName );


	protected :
		// == Types.
		/** The state of one export. */
		struct MX_WRITER {
			const CDisasmDocument *									pddDoc = nullptr;	/**< The document. */
			const MX_SINK *											psSink = nullptr;	/**< The sink. */
			std::string												sBuffer;			/**< Text not yet given to the sink. */
			MX_OPTIONS												oOptions;			/**< The options. */
			bool													bStopped = false;	/**< The sink asked to stop. */


			// == Functions.
			/**
			 * Adds a line (and its line ending).
			 *
			 * \param _wsLine The line.
			 **/
			void													Line( const std::wstring &_wsLine );

			/**
			 * Gives the sink what is buffered.
			 *
			 * \return Returns false if the sink asked to stop.
			 **/
			bool													Flush();

			/**
			 * Determines whether an address is in the range being written.
			 *
			 * \param _ui64Address The address.
			 * \return Returns true if the address is written.
			 **/
			bool													InRange( uint64_t _ui64Address ) const;
		};


		// == Functions.
		/**
		 * Writes the lines that describe the source, as comments.
		 *
		 * \param _wWriter The writer.
		 * \param _wsComment The comment characters (with the space after them).
		 **/
		static void													WriteAbout( MX_WRITER &_wWriter, const std::wstring &_wsComment );

		/**
		 * Writes assembly source or a listing.
		 *
		 * \param _wWriter The writer.
		 * \param _bListing True for a listing (addresses and bytes), false for assembly source.
		 **/
		static void													WriteListing( MX_WRITER &_wWriter, bool _bListing );

		/**
		 * Writes a map.
		 *
		 * \param _wWriter The writer.
		 **/
		static void													WriteMap( MX_WRITER &_wWriter );

		/**
		 * Writes a C header.
		 *
		 * \param _wWriter The writer.
		 **/
		static void													WriteHeader( MX_WRITER &_wWriter );

		/**
		 * Writes an IDC or Python script.
		 *
		 * \param _wWriter The writer.
		 * \param _bPython True for Python, false for IDC.
		 **/
		static void													WriteScript( MX_WRITER &_wWriter, bool _bPython );

		/**
		 * Gets the segments of the space being viewed (one for the whole space if the source has none).
		 *
		 * \param _ddDoc The document.
		 * \param _vSegments Receives the segments, sorted by address.
		 **/
		static void													Segments( const CDisasmDocument &_ddDoc, std::vector<CDisasmSource::MX_SEGMENT> &_vSegments );

		/**
		 * Appends a number in hexadecimal with a fixed number of digits.
		 *
		 * \param _wsDst The text.
		 * \param _ui64Value The value.
		 * \param _ui32Digits The number of digits.
		 **/
		static void													AppendHex( std::wstring &_wsDst, uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Appends a quoted string literal (C, IDC, or Python escapes).
		 *
		 * \param _wsDst The text.
		 * \param _wsText The string.
		 * \param _bPython True for a Python u'' literal (backslash-u escapes), false for a C or IDC "" literal (UTF-8 backslash-x escapes).
		 **/
		static void													AppendQuoted( std::wstring &_wsDst, const std::wstring &_wsText, bool _bPython );

		/**
		 * Splits a template into lines and writes them: ` ends a line, and a run of ~ starts a new line indented by one tab for each ~.
		 *
		 * \param _wWriter The writer.
		 * \param _swsTemplate The template.
		 **/
		static void													WriteTemplate( MX_WRITER &_wWriter, const CSecureWString &_swsTemplate );

		/**
		 * Pads a string with spaces to a width (at least one space is added if the string is not empty and is that wide already).
		 *
		 * \param _wsText The text.
		 * \param _sWidth The width.
		 **/
		static void													Pad( std::wstring &_wsText, size_t _sWidth );
	};

}	// namespace mx
