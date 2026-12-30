#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <string>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmPatches
	 * \brief The list of changes made to a source's bytes, with the bytes they replaced so each can be undone.  Changes to a file are
	 *	kept by file offset (so the same byte seen at two addresses, or in two banks, is one change); changes to live memory are kept by
	 *	address within their space.  Overlapping changes merge, and a change whose bytes are all back to the original disappears.
	 *
	 * Also reads and writes IPS patches and x64dbg .1337 patches.
	 **/
	class CDisasmPatches {
	public :
		// == Enumerations.
		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_L_MAX_PATCHES												= 100000,				/**< The most changes kept. */
			MX_L_IPS_MAX_OFFSET												= 0xFFFFFF,				/**< The last offset an IPS patch can change. */
			MX_L_IPS_EOF													= 0x454F46,				/**< The offset that reads as "EOF" in an IPS patch. */
		};


		// == Types.
		/** A change. */
		struct MX_PATCH {
			std::vector<uint8_t>									vOriginal;			/**< The bytes before the change. */
			std::vector<uint8_t>									vPatched;			/**< The bytes now. */
			CSecureWString											swsText;			/**< What was written (instructions or a description). */
			uint64_t												ui64Address = 0;	/**< The address of the first byte, in the space the change was made in. */
			uint64_t												ui64Offset = UINT64_MAX;	/**< The offset of the first byte in the file (MX_PT_FILE). */
			uint64_t												ui64SpaceFirst = 0;	/**< The first address of the space (MX_PT_MEMORY; with ui32Region it identifies the space). */
			uint32_t												ui32Region = 0;		/**< The region of the space (MX_PT_MEMORY). */
			uint32_t												ui32Bank = CDisasmSource::MX_SV_NO_BANK;	/**< The bank viewed when the change was made. */
			uint32_t												ui32Id = 0;			/**< An ID that stays the same while the change exists. */
			uint8_t													ui8Target = CDisasmSource::MX_PT_NONE;	/**< CDisasmSource::MX_PATCH_TARGETS. */


			// == Functions.
			/**
			 * Gets the first key (the file offset or the address).
			 *
			 * \return Returns the key.
			 **/
			inline uint64_t											Key() const { return ui8Target == CDisasmSource::MX_PT_FILE ? ui64Offset : ui64Address; }

			/**
			 * Determines whether another change is kept in the same place (the file, or the same space of memory).
			 *
			 * \param _pOther The other change.
			 * \return Returns true if their keys can be compared.
			 **/
			inline bool												SamePlace( const MX_PATCH &_pOther ) const {
				if ( ui8Target != _pOther.ui8Target ) { return false; }
				return ui8Target == CDisasmSource::MX_PT_FILE || (ui32Region == _pOther.ui32Region && ui64SpaceFirst == _pOther.ui64SpaceFirst);
			}
		};

		/** One record of an IPS patch, or one change of a .1337 patch. */
		struct MX_RECORD {
			std::vector<uint8_t>									vBytes;				/**< The new bytes. */
			std::vector<uint8_t>									vOld;				/**< The old bytes (.1337 only). */
			uint64_t												ui64Offset = 0;		/**< The file offset (IPS) or the RVA (.1337). */
		};


		// == Functions.
		/**
		 * Gets the changes, sorted by place and key.
		 *
		 * \return Returns the changes.
		 **/
		const std::vector<MX_PATCH> &								Patches() const { return m_vPatches; }

		/**
		 * Forgets every change.
		 **/
		void														Clear();

		/**
		 * Finds a change by its ID.
		 *
		 * \param _ui32Id The ID.
		 * \return Returns the index of the change, or SIZE_MAX.
		 **/
		size_t														Find( uint32_t _ui32Id ) const;

		/**
		 * Records a change.  It merges with the changes it overlaps (keeping their original bytes), and is dropped if every byte is back
		 *	to the original.
		 *
		 * \param _pPatch The change (its ID is assigned).
		 * \return Returns the ID of the change that now holds the bytes, or 0 if nothing is left.
		 **/
		uint32_t													Record( const MX_PATCH &_pPatch );

		/**
		 * Forgets a change.
		 *
		 * \param _ui32Id The ID.
		 * \return Returns true if the change existed.
		 **/
		bool														Remove( uint32_t _ui32Id );

		/**
		 * Determines whether any byte of a range is changed.
		 *
		 * \param _pPlace A change whose target, region, and space say where to look.
		 * \param _ui64Key The file offset or address of the first byte.
		 * \param _ui64Size The number of bytes.
		 * \return Returns true if a byte of the range is changed.
		 **/
		bool														Covers( const MX_PATCH &_pPlace, uint64_t _ui64Key, uint64_t _ui64Size ) const;

		/**
		 * Gets the original byte at a key, if it is changed.
		 *
		 * \param _pPlace A change whose target, region, and space say where to look.
		 * \param _ui64Key The file offset or address.
		 * \param _ui8Original Receives the original byte.
		 * \return Returns true if the byte is changed.
		 **/
		bool														Original( const MX_PATCH &_pPlace, uint64_t _ui64Key, uint8_t &_ui8Original ) const;

		/**
		 * Counts the changes to a target.
		 *
		 * \param _ui8Target The CDisasmSource::MX_PATCH_TARGETS value.
		 * \return Returns the number of changes.
		 **/
		size_t														Count( uint8_t _ui8Target ) const;

		/**
		 * Writes the changes to the file as an IPS patch.
		 *
		 * \param _pvFile The file as patched (for the byte before a change at the offset that reads as "EOF"), or nullptr.
		 * \param _vIps Receives the patch.
		 * \return Returns false if a change lies past the 16 MiB an IPS patch can reach.
		 **/
		bool														ToIps( const std::vector<uint8_t> * _pvFile, std::vector<uint8_t> &_vIps ) const;

		/**
		 * Reads an IPS patch.
		 *
		 * \param _vIps The patch.
		 * \param _vRecords Receives the records (RLE records are expanded).
		 * \return Returns true if the patch is valid.
		 **/
		static bool													FromIps( const std::vector<uint8_t> &_vIps, std::vector<MX_RECORD> &_vRecords );

		/**
		 * Writes changes as an x64dbg .1337 patch.
		 *
		 * \param _swsModule The module name for the first line.
		 * \param _vRvas The RVA of the first byte of each change in Patches() (UINT64_MAX to leave a change out).
		 * \param _b64 True to write 16-digit RVAs.
		 * \param _swsText Receives the patch.
		 * \return Returns the number of bytes written.
		 **/
		size_t														To1337( const CSecureWString &_swsModule, const std::vector<uint64_t> &_vRvas, bool _b64, CSecureWString &_swsText ) const;

		/**
		 * Reads an x64dbg .1337 patch.
		 *
		 * \param _swsText The patch.
		 * \param _swsModule Receives the module name (the first > line).
		 * \param _vRecords Receives the changes, one byte each, merged into runs where they follow each other.
		 * \return Returns true if at least one change was read and every line was understood.
		 **/
		static bool													From1337( const CSecureWString &_swsText, CSecureWString &_swsModule, std::vector<MX_RECORD> &_vRecords );


	protected :
		// == Members.
		/** The changes. */
		std::vector<MX_PATCH>										m_vPatches;
		/** The next ID. */
		uint32_t													m_ui32NextId = 1;


		// == Functions.
		/**
		 * Sorts the changes.
		 **/
		void														Sort();
	};

}	// namespace mx
