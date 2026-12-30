#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPsxSource
	 * \brief A PlayStation executable (PS-X EXE), also run by the PlayStation 2 I/O processor in PlayStation mode.
	 *
	 * Description: The text of the file is loaded at its t_addr; the entry point (pc0) and global pointer (gp0) get symbols.
	 */
	class CDisasmPsxSource : public CDisasmSource {
	public :
		CDisasmPsxSource();
		virtual ~CDisasmPsxSource();


		// == Enumerations.
		/** Results of Load(). */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< Loaded. */
			MX_LR_NOT_PSX,																			/**< The file is not a PS-X EXE. */
			MX_LR_BAD_HEADER,																		/**< The header is damaged. */
			MX_LR_TRUNCATED,																		/**< The file is shorter than its header says (the missing bytes read as unreadable). */
			MX_LR_OUT_OF_MEMORY,																	/**< Memory ran out. */
		};

		/** Layout. */
		enum MX_PSX_LAYOUT : uint32_t {
			MX_PL_HEADER												= 0x800,				/**< The size of the header; the text follows it. */
			MX_PL_MAX_TEXT												= 0x00800000,			/**< The most bytes of text (8 MiB, beyond the memory of any PlayStation). */
		};


		// == Functions.
		/**
		 * Loads a PS-X EXE.
		 *
		 * \param _vFile The file (taken).
		 * \param _swsName The file name.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName );

		/**
		 * Determines whether bytes start a PS-X EXE.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns true if the bytes start with the PS-X EXE signature.
		 **/
		static bool													IsPsx( const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Gets the number of spaces.
		 *
		 * \return Returns 1 once a file is loaded.
		 **/
		virtual size_t												Spaces() const override { return m_vFile.empty() ? 0 : 1; }

		/**
		 * Describes a space.
		 *
		 * \param _sSpace The space.
		 * \param _sSpaceInfo Receives the description.
		 * \return Returns true if the space exists.
		 **/
		virtual bool												Space( size_t _sSpace, MX_SPACE &_sSpaceInfo ) const override;

		/**
		 * Reads bytes.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The first address.
		 * \param _pui8Dst Receives the bytes.
		 * \param _sSize The number of bytes wanted.
		 * \return Returns the number of bytes read.
		 **/
		virtual size_t												Read( size_t _sSpace, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) const override;

		/**
		 * Gets the name of the file.
		 *
		 * \return Returns the name.
		 **/
		virtual CSecureWString										Name() const override { return m_swsName; }

		/**
		 * Gets the offset in the file of an address.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The address.
		 * \param _ui64Offset Receives the offset.
		 * \return Returns true if the byte comes from the file.
		 **/
		virtual bool												FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Gets how the bytes of a space can be changed.
		 *
		 * \param _sSpace The space.
		 * \return Returns MX_PT_FILE.
		 **/
		virtual uint8_t												PatchTarget( size_t _sSpace ) const override { return (_sSpace == 0 && !m_vFile.empty()) ? uint8_t( MX_PT_FILE ) : uint8_t( MX_PT_NONE ); }

		/**
		 * Changes bytes of the file.
		 *
		 * \param _ui64Offset The offset.
		 * \param _pui8Src The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns the number of bytes changed.
		 **/
		virtual size_t												PatchFile( uint64_t _ui64Offset, const uint8_t * _pui8Src, size_t _sSize ) override;

		/**
		 * Gets the file as it is now.
		 *
		 * \return Returns the file.
		 **/
		virtual const std::vector<uint8_t> *						FileImage() const override { return m_vFile.empty() ? nullptr : &m_vFile; }

		/**
		 * Gets the address of a byte of the file.
		 *
		 * \param _sSpace The space.
		 * \param _ui64Offset The offset in the file.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the byte is loaded.
		 **/
		virtual bool												AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const override;

		/**
		 * Gets the symbols.
		 *
		 * \param _sSpace The space.
		 * \param _vSymbols Receives the symbols.
		 **/
		virtual void												Symbols( size_t _sSpace, std::vector<MX_SYMBOL> &_vSymbols ) const override;

		/**
		 * Gets the segments.
		 *
		 * \param _sSpace The space.
		 * \param _vSegments Receives the segments.
		 **/
		virtual void												Segments( size_t _sSpace, std::vector<MX_SEGMENT> &_vSegments ) const override;


		/**
		 * Gets the entry point (pc0).
		 *
		 * \return Returns the entry point.
		 **/
		uint32_t													Entry() const { return m_ui32Entry; }

		/**
		 * Gets the address of the text (t_addr).
		 *
		 * \return Returns the address.
		 **/
		uint32_t													TextAddress() const { return m_ui32Text; }

		/**
		 * Gets the size of the text the header gives (t_size).
		 *
		 * \return Returns the size.
		 **/
		uint32_t													TextSize() const { return m_ui32TextSize; }


	protected :
		// == Members.
		/** The file. */
		std::vector<uint8_t>										m_vFile;
		/** The file name. */
		CSecureWString												m_swsName;
		/** The address of the text. */
		uint32_t													m_ui32Text = 0;
		/** The size of the text, as the header gives it. */
		uint32_t													m_ui32TextSize = 0;
		/** The number of bytes of text in the file. */
		uint32_t													m_ui32TextInFile = 0;
		/** The entry point. */
		uint32_t													m_ui32Entry = 0;
		/** The global pointer (0 if none). */
		uint32_t													m_ui32Gp = 0;
		/** The address of the zeroed (bss) area. */
		uint32_t													m_ui32Bss = 0;
		/** The size of the zeroed area. */
		uint32_t													m_ui32BssSize = 0;


		// == Functions.
		/**
		 * Reads a little-endian 32-bit value from the file.
		 *
		 * \param _sOffset The offset.
		 * \return Returns the value.
		 **/
		uint32_t													FileWord( size_t _sOffset ) const;
	};

}	// namespace mx
