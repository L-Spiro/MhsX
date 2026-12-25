#pragma once

#include "../MXMhsX.h"
#include "MXPeResourceFormats.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mx {

	class CPeObject;

	/**
	 * The resources of a PE file as a logical, editable working document.  The tree is read from the file once; edits change the
	 *	working copy inside undoable transactions, and the original is kept for comparison.  The working copy can be serialized to a
	 *	new resource directory and written into a copy of the file (in place, by growing the last section, or as a new section).
	 **/
	class CPeResources {
	public :
		// == Enumerations.
		/** The working state of an entry. */
		enum MX_STATE : uint32_t {
			MX_S_ORIGINAL,												/**< Unmodified. */
			MX_S_ADDED,													/**< Added. */
			MX_S_MODIFIED,												/**< Its payload was changed. */
		};

		/** The kinds of changes. */
		enum MX_CHANGE_KIND : uint32_t {
			MX_C_ADDED,													/**< The entry was added. */
			MX_C_DELETED,												/**< The entry was deleted. */
			MX_C_MODIFIED,												/**< The payload was changed. */
		};

		/** The ways a rebuilt resource directory is written. */
		enum MX_REBUILD_METHOD : uint32_t {
			MX_RM_NONE,													/**< There is nothing to write. */
			MX_RM_IN_PLACE,												/**< Over the existing resource section, which is large enough. */
			MX_RM_GROW_LAST,											/**< By growing the resource section, which is the last section. */
			MX_RM_NEW_SECTION,											/**< In a new section appended to the image. */
			MX_RM_REMOVE,												/**< Every resource was deleted; the data directory entry is cleared. */
			MX_RM_IMPOSSIBLE,											/**< The file cannot be changed safely. */
		};


		// == Types.
		/** A resource type or name: a numeric ID or a string. */
		struct MX_ID {
			bool														bName = false;								/**< True for a string. */
			uint16_t													ui16Id = 0;									/**< The numeric ID. */
			std::wstring												wsName;										/**< The string. */

			/**
			 * Compares two identifiers in resource-directory order (strings first, case-insensitively; then IDs ascending).
			 *
			 * \param _iA The first identifier.
			 * \param _iB The second identifier.
			 * \return Returns a negative value, 0, or a positive value.
			 **/
			static int													Compare( const MX_ID &_iA, const MX_ID &_iB );

			/**
			 * Determines whether two identifiers are the same resource identifier.
			 *
			 * \param _iOther The other identifier.
			 * \return Returns true if they are equal (strings are compared case-insensitively).
			 **/
			bool														operator == ( const MX_ID &_iOther ) const { return Compare( (*this), _iOther ) == 0; }

			/**
			 * Formats the identifier ("#101" or the string).
			 *
			 * \return Returns the text.
			 **/
			std::wstring												Text() const;

			/**
			 * Creates a numeric identifier.
			 *
			 * \param _ui16Id The ID.
			 * \return Returns the identifier.
			 **/
			static MX_ID												Number( uint16_t _ui16Id ) {
				MX_ID iRet;
				iRet.ui16Id = _ui16Id;
				return iRet;
			}

			/**
			 * Parses user input: a decimal or 0x-prefixed number (optionally after '#') becomes an ID, anything else a string.
			 *
			 * \param _wsText The text.
			 * \param _iId Receives the identifier.
			 * \return Returns false if the text is empty or the number is out of range.
			 **/
			static bool													Parse( const std::wstring &_wsText, MX_ID &_iId );
		};

		/** One language entry of a resource. */
		struct MX_ENTRY {
			MX_ID														idType;										/**< The type. */
			MX_ID														idName;										/**< The name. */
			uint16_t													ui16Lang = 0;								/**< The language ID. */
			std::shared_ptr<const std::vector<uint8_t>>					spData;										/**< The payload. */
			uint32_t													ui32CodePage = 0;							/**< The CodePage field. */
			uint32_t													ui32Reserved = 0;							/**< The Reserved field. */
			uint32_t													ui32State = MX_S_ORIGINAL;					/**< The working state (MX_STATE). */
			uint64_t													ui64Key = 0;								/**< A key that identifies the entry for its whole life. */
			bool														bInFile = false;							/**< True if the entry comes from the file. */
			bool														bReadable = true;							/**< False if the payload could not be read completely. */
			uint32_t													ui32DataEntryRva = 0;						/**< The RVA of IMAGE_RESOURCE_DATA_ENTRY. */
			uint32_t													ui32DataRva = 0;							/**< The OffsetToData field. */
			uint32_t													ui32OriginalSize = 0;						/**< The Size field. */
			bool														bFileOffset = false;						/**< True if the payload maps to file data. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset of the payload. */
			bool														bEntryOffset = false;						/**< True if the language directory entry maps to file data. */
			uint64_t													ui64EntryFileOffset = 0;					/**< The file offset of the language directory entry. */

			/**
			 * Gets the payload.
			 *
			 * \return Returns the bytes (an empty vector if there are none).
			 **/
			const std::vector<uint8_t> &								Data() const;
		};

		/** A difference between the original and the working document. */
		struct MX_CHANGE {
			MX_ID														idType;										/**< The type. */
			MX_ID														idName;										/**< The name. */
			uint16_t													ui16Lang = 0;								/**< The language. */
			uint32_t													ui32Kind = MX_C_MODIFIED;					/**< The kind (MX_CHANGE_KIND). */
			uint64_t													ui64OldSize = 0;							/**< The original payload size. */
			uint64_t													ui64NewSize = 0;							/**< The working payload size. */
		};

		/** How a rebuild will change the file. */
		struct MX_PLAN {
			uint32_t													ui32Method = MX_RM_NONE;					/**< The method (MX_REBUILD_METHOD). */
			uint32_t													ui32DirectorySize = 0;						/**< The size of the new resource directory. */
			uint32_t													ui32Rva = 0;								/**< Where it will be placed. */
			uint32_t													ui32Section = 0xFFFFFFFF;					/**< The section that will hold it (or the index of the new section). */
			uint64_t													ui64OldFileSize = 0;						/**< The size of the file now. */
			uint64_t													ui64NewFileSize = 0;						/**< The size of the file after the rebuild. */
			bool														bSignatureRemoved = false;					/**< True if the certificate table must be removed. */
			bool														bSignatureInvalidated = false;				/**< True if a signature remains but will no longer match. */
			bool														bChecksumUpdated = false;					/**< True if the PE checksum will be recomputed. */
			bool														bOverlayMoved = false;						/**< True if data after the sections moves. */
			std::wstring												wsReason;									/**< Why the rebuild is impossible, or a description of the method. */
		};


		// == Functions.
		/**
		 * Reads the resource tree of a PE file and resets the working document.
		 *
		 * \param _poPe The PE file.
		 * \return Returns false if the resource directory exists but could not be read at all.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Gets the working entries, sorted by type, name, and language.
		 *
		 * \return Returns the entries.
		 **/
		const std::vector<MX_ENTRY> &									Entries() const { return m_vEntries; }

		/**
		 * Gets the entries as they are in the file.
		 *
		 * \return Returns the entries.
		 **/
		const std::vector<MX_ENTRY> &									Original() const { return m_vOriginal; }

		/**
		 * Gets the problems found while reading the tree.
		 *
		 * \return Returns the problems.
		 **/
		const std::vector<std::wstring> &								Issues() const { return m_vIssues; }

		/**
		 * Gets the RVA of the resource directory in the file.
		 *
		 * \return Returns the RVA, or 0.
		 **/
		uint32_t														DirectoryRva() const { return m_ui32RootRva; }

		/**
		 * Finds an entry.
		 *
		 * \param _idType The type.
		 * \param _idName The name.
		 * \param _ui16Lang The language.
		 * \return Returns the index in Entries(), or SIZE_MAX.
		 **/
		size_t															Find( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang ) const;

		/**
		 * Finds an entry by its key.
		 *
		 * \param _ui64Key The key.
		 * \return Returns the index in Entries(), or SIZE_MAX.
		 **/
		size_t															FindKey( uint64_t _ui64Key ) const;

		/**
		 * Finds the best entry for a type and name (the given language, else the first language).
		 *
		 * \param _idType The type.
		 * \param _idName The name.
		 * \param _ui16Lang The preferred language.
		 * \return Returns the index in Entries(), or SIZE_MAX.
		 **/
		size_t															FindAnyLanguage( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang ) const;

		/**
		 * Finds the icon or cursor groups that refer to an image.
		 *
		 * \param _sEntry The index of an RT_ICON or RT_CURSOR entry.
		 * \return Returns the indices of the groups.
		 **/
		std::vector<size_t>												ReferencingGroups( size_t _sEntry ) const;

		/**
		 * Adds a resource from a file, converting the file to the resource format (ICO and CUR files become a group and its images).
		 *
		 * \param _idType The type.
		 * \param _idName The name.
		 * \param _ui16Lang The language.
		 * \param _vFile The file.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the resource was added (as one transaction).
		 **/
		bool															ImportAdd( const MX_ID &_idType, const MX_ID &_idName, uint16_t _ui16Lang, const std::vector<uint8_t> &_vFile, std::wstring &_wsError );

		/**
		 * Replaces the payload of an entry from a file, converting the file to the resource format.
		 *
		 * \param _sEntry The index of the entry.
		 * \param _vFile The file.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the entry was replaced (as one transaction).
		 **/
		bool															ImportReplace( size_t _sEntry, const std::vector<uint8_t> &_vFile, std::wstring &_wsError );

		/**
		 * Deletes an entry (a group also loses the images only it refers to).
		 *
		 * \param _sEntry The index of the entry.
		 * \param _wsError Receives the reason if the deletion is blocked.
		 * \return Returns true if the entry was deleted (as one transaction).
		 **/
		bool															Delete( size_t _sEntry, std::wstring &_wsError );

		/**
		 * Describes what deleting an entry would do, or why it is blocked.
		 *
		 * \param _sEntry The index of the entry.
		 * \param _bBlocked Receives true if the deletion would be refused.
		 * \return Returns the description.
		 **/
		std::wstring													DeleteConsequences( size_t _sEntry, bool &_bBlocked ) const;

		/**
		 * Replaces the payload of an entry with new bytes.
		 *
		 * \param _sEntry The index of the entry.
		 * \param _vData The new payload.
		 * \param _wsLabel The name of the transaction.
		 * \return Returns true if the entry was changed (as one transaction).
		 **/
		bool															SetData( size_t _sEntry, const std::vector<uint8_t> &_vData, const std::wstring &_wsLabel );

		/**
		 * Reverts the last transaction.
		 *
		 * \return Returns true if a transaction was reverted.
		 **/
		bool															Undo();

		/**
		 * Determines whether a transaction can be reverted.
		 *
		 * \return Returns true if there is a transaction.
		 **/
		bool															CanUndo() const { return m_vUndo.size() != 0; }

		/**
		 * Gets the name of the last transaction.
		 *
		 * \return Returns the name, or an empty string.
		 **/
		std::wstring													UndoLabel() const { return m_vUndo.size() ? m_vUndo.back().wsLabel : std::wstring(); }

		/**
		 * Gets the names of the transactions, oldest first.
		 *
		 * \return Returns the names.
		 **/
		std::vector<std::wstring>										TransactionLabels() const;

		/**
		 * Lists the differences between the original and the working document.
		 *
		 * \return Returns the changes.
		 **/
		std::vector<MX_CHANGE>											Changes() const;

		/**
		 * Determines whether the working document differs from the file.
		 *
		 * \return Returns true if there are changes.
		 **/
		bool															HasChanges() const;

		/**
		 * Serializes the working document as a resource directory.
		 *
		 * \param _ui32BaseRva The RVA at which the directory will be placed.
		 * \param _vOut Receives the bytes.
		 * \return Returns false if the directory would be too large.
		 **/
		bool															Serialize( uint32_t _ui32BaseRva, std::vector<uint8_t> &_vOut ) const;

		/**
		 * Determines how the working document would be written into a file.
		 *
		 * \param _vFile The file, as it is on disk.
		 * \param _pPlan Receives the plan.
		 * \return Returns false if the file is not a PE file this code can change.
		 **/
		bool															PlanRebuild( const std::vector<uint8_t> &_vFile, MX_PLAN &_pPlan ) const;

		/**
		 * Writes the working document into a file image.
		 *
		 * \param _vFile The file, as it is on disk; receives the rebuilt file.
		 * \param _pPlan Receives the plan that was carried out.
		 * \return Returns false (leaving _vFile unchanged) if the rebuild is impossible.
		 **/
		bool															Rebuild( std::vector<uint8_t> &_vFile, MX_PLAN &_pPlan ) const;

		/**
		 * Computes the PE checksum of a file.
		 *
		 * \param _vFile The file.
		 * \param _sChecksumOffset The offset of the CheckSum field (treated as 0).
		 * \return Returns the checksum.
		 **/
		static uint32_t													Checksum( const std::vector<uint8_t> &_vFile, size_t _sChecksumOffset );

		/**
		 * Sorts entries in resource-directory order.
		 *
		 * \param _vEntries The entries.
		 **/
		static void														Sort( std::vector<MX_ENTRY> &_vEntries );

		/**
		 * Gets the display name of a type ("Icon Group" for standard types, otherwise the identifier).
		 *
		 * \param _idType The type.
		 * \return Returns the name.
		 **/
		static std::wstring												TypeDisplayName( const MX_ID &_idType );

		/**
		 * Gets the constant or identifier of a type ("RT_GROUP_ICON" for standard types, otherwise the identifier).
		 *
		 * \param _idType The type.
		 * \return Returns the text.
		 **/
		static std::wstring												TypeConstantName( const MX_ID &_idType );


	protected :
		// == Types.
		/** A transaction that can be reverted. */
		struct MX_UNDO {
			std::wstring												wsLabel;									/**< The name. */
			std::vector<MX_ENTRY>										vEntries;									/**< The entries before the transaction. */
		};

		/** The headers of a file image that a rebuild needs. */
		struct MX_HEADERS {
			size_t														sPe = 0;									/**< The offset of the PE signature. */
			size_t														sOpt = 0;									/**< The offset of the optional header. */
			size_t														sSections = 0;								/**< The offset of the section table. */
			size_t														sDataDirs = 0;								/**< The offset of the data directories. */
			uint32_t													ui32DataDirs = 0;							/**< NumberOfRvaAndSizes. */
			uint16_t													ui16Sections = 0;							/**< NumberOfSections. */
			uint32_t													ui32SectionAlign = 0;						/**< SectionAlignment. */
			uint32_t													ui32FileAlign = 0;							/**< FileAlignment. */
			uint32_t													ui32SizeOfHeaders = 0;						/**< SizeOfHeaders. */
			bool														b64 = false;								/**< True for PE32+. */
		};

		/** A section header read from a file image. */
		struct MX_SECTION {
			uint32_t													ui32VirtualSize = 0;						/**< VirtualSize. */
			uint32_t													ui32Va = 0;									/**< VirtualAddress. */
			uint32_t													ui32RawSize = 0;							/**< SizeOfRawData. */
			uint32_t													ui32RawPtr = 0;								/**< PointerToRawData. */
		};


		// == Members.
		/** The working entries. */
		std::vector<MX_ENTRY>											m_vEntries;
		/** The entries as read from the file. */
		std::vector<MX_ENTRY>											m_vOriginal;
		/** The transactions, oldest first. */
		std::vector<MX_UNDO>											m_vUndo;
		/** The problems found while reading the tree. */
		std::vector<std::wstring>										m_vIssues;
		/** The RVA of the resource directory in the file. */
		uint32_t														m_ui32RootRva = 0;
		/** The TimeDateStamp of the root directory. */
		uint32_t														m_ui32TimeDateStamp = 0;
		/** The version of the root directory (major in the low WORD). */
		uint32_t														m_ui32DirVersion = 0;
		/** The next key to assign. */
		uint64_t														m_ui64NextKey = 1;


		// == Functions.
		/**
		 * Starts a transaction.
		 *
		 * \param _wsLabel The name of the transaction.
		 **/
		void															Begin( const std::wstring &_wsLabel );

		/**
		 * Abandons the transaction just started, restoring the entries.
		 **/
		void															Abandon();

		/**
		 * Adds an entry to the working document (inside a transaction).
		 *
		 * \param _eEntry The entry.
		 * \return Returns the index of the new entry.
		 **/
		size_t															Insert( MX_ENTRY _eEntry );

		/**
		 * Gets an ID that no entry of a type uses in any language.
		 *
		 * \param _ui16Type The type.
		 * \param _vReserved IDs to avoid as well.
		 * \return Returns the ID, or 0 if every ID is used.
		 **/
		uint16_t														UnusedId( uint16_t _ui16Type, const std::vector<uint16_t> &_vReserved ) const;

		/**
		 * Converts a file to the payload of a non-group resource type.
		 *
		 * \param _idType The type.
		 * \param _idName The name (used for string-table blocks).
		 * \param _vFile The file.
		 * \param _vOut Receives the payload.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the file was converted.
		 **/
		bool															ConvertFile( const MX_ID &_idType, const MX_ID &_idName, const std::vector<uint8_t> &_vFile, std::vector<uint8_t> &_vOut, std::wstring &_wsError ) const;

		/**
		 * Writes the images of an ICO or CUR file as a group, reusing the given image IDs first (inside a transaction).
		 *
		 * \param _idName The name of the group.
		 * \param _ui16Lang The language.
		 * \param _bCursor True for cursors.
		 * \param _vImages The images.
		 * \param _vReuse IDs to overwrite first.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the group and its images were written.
		 **/
		bool															WriteGroup( const MX_ID &_idName, uint16_t _ui16Lang, bool _bCursor, const std::vector<CPeResourceFormats::MX_ICO_IMAGE> &_vImages,
			const std::vector<uint16_t> &_vReuse, std::wstring &_wsError );

		/**
		 * Reads the headers of a file image.
		 *
		 * \param _vFile The file.
		 * \param _hHeaders Receives the headers.
		 * \param _vSections Receives the sections.
		 * \return Returns false if the file is not a PE file.
		 **/
		static bool														ReadHeaders( const std::vector<uint8_t> &_vFile, MX_HEADERS &_hHeaders, std::vector<MX_SECTION> &_vSections );

		/**
		 * Reads a DWORD from a file image.
		 *
		 * \param _vFile The file.
		 * \param _sOff The offset.
		 * \return Returns the value, or 0 if it is out of range.
		 **/
		static uint32_t													Rd32( const std::vector<uint8_t> &_vFile, size_t _sOff );

		/**
		 * Writes a DWORD into a file image.
		 *
		 * \param _vFile The file.
		 * \param _sOff The offset.
		 * \param _ui32Val The value.
		 **/
		static void														Wr32( std::vector<uint8_t> &_vFile, size_t _sOff, uint32_t _ui32Val );

		/**
		 * Rounds a value up to a power-of-two alignment.
		 *
		 * \param _ui64Value The value.
		 * \param _ui64Align The alignment (values below 1 are treated as 1).
		 * \return Returns the aligned value.
		 **/
		static uint64_t													AlignUp( uint64_t _ui64Value, uint64_t _ui64Align );
	};

}	// namespace mx
