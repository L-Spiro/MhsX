#pragma once

#include "../MXMhsX.h"
#include "../Utilities/MXStream.h"
#include "../Utilities/MXUtilities.h"

#include <LSONJson.h>

#include <atomic>
#include <string>
#include <vector>


#define MX_FOUND_ADDRESS_VERSION							6


namespace mx {

	class CMemHack;
	class CProcess;

	// == Enumerations.
	// Types of items that can go into the Found Addresses list.
	enum MX_FOUND_ADDRESS_TYPES {
		MX_FAT_INVALID,										// This base class.
		MX_FAT_FOUND_ADDRESS,								// A normal Found Address with locking mechanisms and scripts etc.
		MX_FAT_FOLDER,										// An organizational item that can have child items.
		MX_FAT_CODE,										// A text item that is assembled into machine language for a selectable target machine.
	};

	class CFoundAddressBase {
	public :
		virtual ~CFoundAddressBase();

		// == Functions.
		// Gets the ID of this item (0 is invalid.)
		inline size_t										Id() const { return m_sId; }

		// Gets the ID of the parent item.
		inline size_t										Parent() const { return m_sParent; }

		// Unparents the item.
		inline void											UnParent() {
			m_sParent = 0;
		}

		// Adds an item as a child to this item.
		inline bool											AddChild( CFoundAddressBase * _pfabOther ) {
			try {
				if ( _pfabOther ) {
					if ( HasChild( _pfabOther->Id() ) ) {
						m_vChildren.push_back( _pfabOther->Id() );
					}
					_pfabOther->m_sParent = Id();
				}
				return true;
			}
			catch ( ... ) { return false; }
		}

		// Removes a child from this item.
		inline void											RemoveChild( CFoundAddressBase * _pfabOther ) {
			try {
				if ( _pfabOther ) {
					auto aFound = std::find( m_vChildren.begin(), m_vChildren.end(), _pfabOther->Id() );
					if ( aFound != m_vChildren.end() ) {
						m_vChildren.erase( aFound );
						_pfabOther->m_sParent = 0;
					}
				}
			}
			catch ( ... ) {}
		}

		// Do we have the given child?
		inline bool											HasChild( size_t _sId ) const {
			return std::find( m_vChildren.begin(), m_vChildren.end(), _sId ) == m_vChildren.end();
		}

		// Gets the array of children.
		inline const std::vector<size_t> &					Children() const { return m_vChildren; }

		// Gets the name of the item.
		inline const std::wstring &							Name() const { return m_wsName; }

		// Gets the name of the item.
		inline const std::wstring &							SetName( const std::wstring &_wsName ) { m_wsName = _wsName; return _wsName; }

		// Gets the item type.
		virtual MX_FOUND_ADDRESS_TYPES						Type() const { return MX_FAT_INVALID; }

		// Gets the item display color.
		virtual const RGBQUAD &								Color() const { return m_rgbqColor; }

		// Sets the display color.
		inline CFoundAddressBase &							SetColor( BYTE _bR, BYTE _bG, BYTE _bB, BYTE _bA ) {
			m_rgbqColor.rgbRed = _bR;
			m_rgbqColor.rgbGreen = _bG;
			m_rgbqColor.rgbBlue = _bB;
			m_rgbqColor.rgbReserved = _bA;
			return (*this);
		}

		// Gets the Description text.
		inline const std::wstring &							DescriptionText() const { return m_wsName; }

		// Sets the Decscription text.
		inline const std::wstring &							SetDescriptionText( std::wstring _wsText ) { m_wsName = _wsText; return m_wsName; }

		// Gets the Address text.
		virtual std::wstring								AddressText() const { return std::wstring(); }

		// Gets the Value text.
		virtual std::wstring								ValueText( bool * _pbRead = nullptr ) const { return std::wstring(); }

		// Gets the locked status.
		virtual bool										Locked() const { return false; }

		// Gets the Value When Locked text.
		virtual std::wstring								ValueWhenLockedText() const { return std::wstring(); }

		// Gets the Max Value When Locked text.
		virtual std::wstring								MaxValueWhenLockedText() const { return std::wstring(); }

		// Gets the Type text.
		virtual std::wstring								TypeText() const { return std::wstring(); }

		// Dirties the item.  Address and current data need to be updated after this.
		virtual void										Dirty() {}

		// Is the address dynamic?
		virtual bool										SimpleAddress() const { return true; }

		// Called when a process is opened, used to update module/offset addresses.
		virtual void										ProcessOpened() {}

		// Saves to JSON format if _peJson is not nullptr, otherwise it saves to binary stored in _psBinary.
		virtual bool										SaveSettings( lson::CJson::LSON_ELEMENT * _peJson, CStream * _psBinary ) const;

		// Loads settings from either a JSON object or a byte buffer.
		virtual bool										LoadSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjJson, lson::CJsonContainer * _pjcContainer, CStream * _psBinary, uint32_t _ui32Version, size_t &_sId );

		// Remaps ID's after a file load.
		void												RemapIds( const std::map<size_t, size_t> &_mMap );

		// Writes to memory (optionally byte-swapping).
		static bool											WriteProcessMemory_PreProcessed( CMemHack * _pmhMemHack,
			uint64_t _ui64BaseAddress, const std::vector<std::vector<uint8_t>> &_vBuffer, bool _bContiguous, uint32_t _ui32Stride, CUtilities::MX_BYTESWAP _bsSwap, SIZE_T * _lpNumberOfBytesWritten = nullptr );

		/**
		 * Writes to memory (optionally byte-swapping) through a given address space.
		 *
		 * \param _ppProcess The address space.
		 * \param _ui64BaseAddress The address of the first value.
		 * \param _vBuffer The values (one entry when _bContiguous is true).
		 * \param _bContiguous True if the values are written as one block.
		 * \param _ui32Stride The distance between values when _bContiguous is false.
		 * \param _bsSwap The byte-swapping.
		 * \param _lpNumberOfBytesWritten If not nullptr, receives the number of bytes written.
		 * \return Returns true if every value was written.
		 **/
		static bool											WriteProcessMemory_PreProcessed( CProcess * _ppProcess,
			uint64_t _ui64BaseAddress, const std::vector<std::vector<uint8_t>> &_vBuffer, bool _bContiguous, uint32_t _ui32Stride, CUtilities::MX_BYTESWAP _bsSwap, SIZE_T * _lpNumberOfBytesWritten = nullptr );
			


	protected :
		CFoundAddressBase( CMemHack * _pmhMemHack );
		

		// == Members.
		// The ID of the current item.
		size_t												m_sId = 0;
		// The parent item.
		size_t												m_sParent = 0;
		// The name of the item.
		std::wstring										m_wsName;
		// The children items.
		std::vector<size_t>									m_vChildren;
		// The color of the item in the display.  If rgbReserved is 0, use the default display color.
		RGBQUAD												m_rgbqColor = { .rgbBlue = 0xFF, .rgbGreen = 0xFF, .rgbRed = 0xFF, .rgbReserved = 0 };
		// Pointer to the MemHack object.
		CMemHack *											m_pmhMemHack = nullptr;
		

		// The number of instances of this class.
		static std::atomic<size_t>							s_aClassCount;
		// The ID counter.
		static std::atomic<size_t>							s_aId;
	};

}	// namespace mx
