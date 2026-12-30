#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <vector>


namespace mx {

	/**
	 * Class CDisasm3dsSource
	 * \brief Nintendo 3DS files: homebrew executables (3DSX), executable contents (NCCH/CXI) on their own or inside card images
	 *	(CCI/NCSD) and installable archives (CIA), firmware images (FIRM), and shader binaries (SHBIN, also inside BCSH).
	 *
	 * Description: Each file becomes one or more spaces.  ARM11 code (3DSX, the .code of an NCCH) is laid out at the addresses its
	 *	header gives, with relocations applied (3DSX) or the code decompressed (NCCH .code is often compressed with Nintendo's
	 *	backward LZ77).  Each FIRM section is its own space, decoded for the ARM9 (ARMv5TE) or the ARM11 (ARMv6K) by which entry
	 *	point it holds and where it loads.  A shader binary becomes one PICA200 space with its operand descriptors, entry points,
	 *	labels, and register names.  Encrypted contents cannot be read; decrypted dumps (NoCrypto, as GodMode9 and similar tools
	 *	write them) can.
	 */
	class CDisasm3dsSource : public CDisasmSource {
	public :
		CDisasm3dsSource();
		virtual ~CDisasm3dsSource();


		// == Enumerations.
		/** Results of Load(). */
		enum MX_LOAD_RESULTS : uint32_t {
			MX_LR_OK,																				/**< Loaded. */
			MX_LR_NOT_3DS,																			/**< The file is not a known 3DS format. */
			MX_LR_BAD_HEADER,																		/**< A header is damaged or points outside of the file. */
			MX_LR_ENCRYPTED,																		/**< The contents are encrypted. */
			MX_LR_NO_CODE,																			/**< The file holds no code (an NCCH without an executable, such as a CFA). */
			MX_LR_BAD_COMPRESSION,																	/**< The compressed code is damaged. */
			MX_LR_OUT_OF_MEMORY,																	/**< Memory ran out. */
		};

		/** File formats. */
		enum MX_FORMATS : uint32_t {
			MX_F_NONE,																				/**< Not a 3DS file. */
			MX_F_SHBIN,																				/**< A shader binary (DVLB), possibly inside a BCSH or CGFX file. */
			MX_F_3DSX,																				/**< A homebrew executable. */
			MX_F_NCCH,																				/**< An executable content (CXI). */
			MX_F_NCSD,																				/**< A card image (CCI, .3ds). */
			MX_F_CIA,																				/**< An installable archive. */
			MX_F_FIRM,																				/**< A firmware image. */
		};

		/** Limits and layout. */
		enum MX_LIMITS : uint32_t {
			MX_L_MAX_IMAGE												= 0x10000000,			/**< The most bytes of one space (256 MiB). */
			MX_L_HOMEBREW_BASE											= 0x00100000,			/**< Where 3DSX code is loaded. */
			MX_L_PAGE													= 0x1000,				/**< The size of a page. */
			MX_L_MAX_SHADER_WORDS										= 0x10000,				/**< The most words of shader code accepted. */
		};


		/** Signatures, as little-endian words. */
		enum MX_MAGICS : uint32_t {
			MX_M_DVLB													= 0x424C5644,			/**< DVLB (shader binary). */
			MX_M_DVLP													= 0x504C5644,			/**< DVLP (shader program). */
			MX_M_DVLE													= 0x454C5644,			/**< DVLE (shader entry). */
			MX_M_3DSX													= 0x58534433,			/**< 3DSX. */
			MX_M_NCCH													= 0x4843434E,			/**< NCCH. */
			MX_M_NCSD													= 0x4453434E,			/**< NCSD. */
			MX_M_FIRM													= 0x4D524946,			/**< FIRM. */
			MX_M_BCSH													= 0x48534342,			/**< BCSH (shader resource). */
			MX_M_CGFX													= 0x58464743,			/**< CGFX (graphics resource). */
			MX_M_SMDH													= 0x48444D53,			/**< SMDH (icon and titles). */
			MX_M_CIA_HEADER												= 0x00002020,			/**< The size of a CIA header. */
		};

		/** ExeFS file names, as little-endian 64-bit values. */
		enum MX_EXEFS_NAMES : uint64_t {
			MX_EN_CODE													= 0x00000065646F632EULL,	/**< .code. */
			MX_EN_ICON													= 0x000000006E6F6369ULL,	/**< icon. */
		};


		// == Functions.
		/**
		 * Loads a file.
		 *
		 * \param _vFile The file (taken).
		 * \param _swsName The file name.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													Load( std::vector<uint8_t> &&_vFile, const CSecureWString &_swsName );

		/**
		 * Determines the format of a file from its first bytes.
		 *
		 * \param _pui8Bytes The bytes.
		 * \param _sSize The number of bytes.
		 * \return Returns an MX_FORMATS value (MX_F_NONE if the bytes are not a known 3DS format).
		 **/
		static uint32_t												Detect( const uint8_t * _pui8Bytes, size_t _sSize );

		/**
		 * Gets the number of spaces.
		 *
		 * \return Returns the number of spaces.
		 **/
		virtual size_t												Spaces() const override { return m_vImages.size(); }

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
		 * \return Returns true if the byte comes unchanged from the file.
		 **/
		virtual bool												FileOffset( size_t _sSpace, uint64_t _ui64Address, uint64_t &_ui64Offset ) const override;

		/**
		 * Gets how the bytes of a space can be changed.
		 *
		 * \param _sSpace The space.
		 * \return Returns MX_PT_FILE if bytes of the space come unchanged from the file.
		 **/
		virtual uint8_t												PatchTarget( size_t _sSpace ) const override;

		/**
		 * Changes bytes of the file (and of every space that shows them).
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
		 * \return Returns true if the byte is loaded unchanged.
		 **/
		virtual bool												AddressOfOffset( size_t _sSpace, uint64_t _ui64Offset, uint64_t &_ui64Address ) const override;

		/**
		 * Determines whether the loader changed any byte of a range (3DSX relocations).
		 *
		 * \param _sSpace The space.
		 * \param _ui64Address The first address.
		 * \param _sSize The number of bytes.
		 * \return Returns true if a relocation touches the range.
		 **/
		virtual bool												Relocated( size_t _sSpace, uint64_t _ui64Address, size_t _sSize ) const override;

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
		 * Gets the operand descriptors and register names of a shader space.
		 *
		 * \param _sSpace The space.
		 * \param _dddData Receives the data.
		 * \return Returns true if the space is a shader program with data.
		 **/
		virtual bool												DecoderData( size_t _sSpace, MX_DIS_DECODER_DATA &_dddData ) const override;

		/**
		 * Gets the format of the file.
		 *
		 * \return Returns an MX_FORMATS value.
		 **/
		uint32_t													Format() const { return m_ui32Format; }

		/**
		 * Gets the name of the format of the file.
		 *
		 * \return Returns the name.
		 **/
		CSecureWString												FormatName() const;

		/**
		 * Gets the title of the program (from its SMDH icon data or its extended header), if known.
		 *
		 * \return Returns the title, or an empty string.
		 **/
		const CSecureWString &										Title() const { return m_swsTitle; }

		/**
		 * Decompresses code compressed with Nintendo's backward LZ77 (the .code of an NCCH with CompressExefsCode set).
		 *
		 * \param _pui8Src The compressed bytes.
		 * \param _sSize The number of compressed bytes.
		 * \param _vDst Receives the decompressed bytes.
		 * \return Returns true if the bytes were decompressed.
		 **/
		static bool													DecompressBlz( const uint8_t * _pui8Src, size_t _sSize, std::vector<uint8_t> &_vDst );


	protected :
		// == Types.
		/** A space made from the file. */
		struct MX_IMAGE {
			CSecureWString											swsName;			/**< The name. */
			std::vector<uint8_t>									vBytes;				/**< The bytes, as loaded. */
			std::vector<uint32_t>									vRelocated;			/**< The addresses of words changed by relocations, sorted. */
			std::vector<MX_SYMBOL>									vSymbols;			/**< The symbols. */
			std::vector<MX_SEGMENT>									vSegments;			/**< The segments (those with bFile map bytes of the file unchanged). */
			MX_DIS_DECODER_DATA										dddData;			/**< Data for the decoder (shader programs). */
			uint64_t												ui64Base = 0;		/**< The address of vBytes[0]. */
			uint64_t												ui64TrustFirst = 0;	/**< The first address of read-only memory. */
			uint64_t												ui64TrustEnd = 0;	/**< One past the last address of read-only memory. */
			uint32_t												ui32Architecture = MX_DA_UNKNOWN;	/**< The instruction set. */
			uint32_t												ui32Model = 0;		/**< The CPU model. */
		};


		// == Members.
		/** The file. */
		std::vector<uint8_t>										m_vFile;
		/** The file name. */
		CSecureWString												m_swsName;
		/** The title of the program. */
		CSecureWString												m_swsTitle;
		/** The spaces. */
		std::vector<MX_IMAGE>										m_vImages;
		/** The format (MX_FORMATS). */
		uint32_t													m_ui32Format = MX_F_NONE;


		// == Functions.
		/**
		 * Loads a shader binary.
		 *
		 * \param _sDvlb The offset of the DVLB header.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													LoadShbin( size_t _sDvlb );

		/**
		 * Loads a homebrew executable.
		 *
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													Load3dsx();

		/**
		 * Loads an NCCH.
		 *
		 * \param _sOffset The offset of the NCCH in the file.
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													LoadNcch( size_t _sOffset );

		/**
		 * Loads a firmware image.
		 *
		 * \return Returns an MX_LOAD_RESULTS value.
		 **/
		uint32_t													LoadFirm();

		/**
		 * Reads the title of a program from SMDH icon data.
		 *
		 * \param _sOffset The offset of the SMDH data.
		 * \param _sSize The size of the SMDH data.
		 **/
		void														ReadSmdhTitle( size_t _sOffset, size_t _sSize );

		/**
		 * Reads a little-endian 32-bit value from the file.
		 *
		 * \param _sOffset The offset.
		 * \return Returns the value (0 past the end).
		 **/
		uint32_t													FileWord( size_t _sOffset ) const;

		/**
		 * Reads a little-endian 16-bit value from the file.
		 *
		 * \param _sOffset The offset.
		 * \return Returns the value (0 past the end).
		 **/
		uint16_t													FileHalf( size_t _sOffset ) const;

		/**
		 * Determines whether a range lies in the file.
		 *
		 * \param _ui64Offset The offset.
		 * \param _ui64Size The size.
		 * \return Returns true if every byte of the range is in the file.
		 **/
		bool														InFile( uint64_t _ui64Offset, uint64_t _ui64Size ) const { return _ui64Offset <= m_vFile.size() && _ui64Size <= m_vFile.size() - _ui64Offset; }

		/**
		 * Determines whether 4 bytes of the file are a signature.
		 *
		 * \param _sOffset The offset.
		 * \param _ui32Magic The signature (an MX_MAGICS value).
		 * \return Returns true if the bytes match.
		 **/
		bool														Magic( size_t _sOffset, uint32_t _ui32Magic ) const { return InFile( _sOffset, 4 ) && FileWord( _sOffset ) == _ui32Magic; }

		/**
		 * Reads a zero-terminated ASCII name from the file.
		 *
		 * \param _sOffset The offset of the name.
		 * \param _sEnd One past the last byte the name may use.
		 * \return Returns the name.
		 **/
		CSecureWString												FileName( size_t _sOffset, size_t _sEnd ) const;
	};

}	// namespace mx
