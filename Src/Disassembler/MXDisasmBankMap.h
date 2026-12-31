#pragma once

#include "../MXMhsX.h"
#include "MXDisasmSource.h"

#include <cstdint>
#include <map>
#include <vector>


namespace mx {

	/**
	 * Class CDisasmBankMap
	 * \brief What is mapped into one live address space (a CPU bus): the spans of the space and, for each span with a simple
	 *	one-to-one backing, the region and address of the storage behind it (such as the PRG-ROM bank a NES mapper has switched in).
	 *
	 * Each mapping of a span gets a bank number that depends only on the backing region and on how far the span is moved from its
	 *	backing (backing address - address), so the same storage mapped at the same addresses always gets the same number, in every
	 *	session.  Data the user attaches to a banked address is kept under that number, so it follows the code it was attached to and
	 *	is hidden while other storage is mapped there.
	 *
	 * The map also remembers what it has seen mapped: for each backing region, the addresses it appears at, the size of its smallest
	 *	switchable window, and where each part of it was last seen.  That is enough to show a bank that is not mapped in at the
	 *	addresses its code was built to run at.
	 **/
	class CDisasmBankMap {
	public :
		// == Enumerations.
		/** Special values. */
		enum MX_VALUES : uint32_t {
			MX_V_NO_REGION													= 0xFFFFFFFFU,			/**< A span with no simple backing. */
			MX_V_MIN_WINDOW													= 0x100,				/**< The smallest window size remembered. */
			MX_V_MAX_SPANS													= 1024,					/**< The most spans kept for a space. */
			MX_V_MAX_SEEN													= 4096,					/**< The most observations kept for a backing region. */
		};

		/** Span flags (the MHS X emulator API's MHSX_EMU_MEMORY_FLAGS). */
		enum MX_SPAN_FLAGS : uint32_t {
			MX_SF_READ														= (1U << 0),			/**< The bytes can be viewed. */
			MX_SF_WRITE														= (1U << 1),			/**< The bytes can be written. */
			MX_SF_EXECUTE													= (1U << 2),			/**< The bytes can hold code. */
			MX_SF_RAM														= (1U << 4),			/**< RAM. */
			MX_SF_ROM														= (1U << 5),			/**< ROM. */
			MX_SF_IO														= (1U << 6),			/**< Device registers. */
		};


		// == Types.
		/** A span of the space with uniform properties. */
		struct MX_SPAN {
			uint64_t														ui64First = 0;											/**< The first address. */
			uint64_t														ui64Last = 0;											/**< The last address (inclusive). */
			uint32_t														ui32Flags = 0;											/**< MX_SPAN_FLAGS (0 for unmapped addresses). */
			uint32_t														ui32BackingRegion = MX_V_NO_REGION;						/**< The region holding the backing storage, or MX_V_NO_REGION. */
			uint64_t														ui64BackingAddress = 0;									/**< The backing address of ui64First. */


			// == Operators.
			/**
			 * Compares spans.
			 *
			 * \param _sOther The other span.
			 * \return Returns true if the spans are the same.
			 **/
			bool															operator == ( const MX_SPAN &_sOther ) const {
				return ui64First == _sOther.ui64First && ui64Last == _sOther.ui64Last && ui32Flags == _sOther.ui32Flags &&
					ui32BackingRegion == _sOther.ui32BackingRegion && (ui32BackingRegion == MX_V_NO_REGION || ui64BackingAddress == _sOther.ui64BackingAddress);
			}


			// == Functions.
			/**
			 * Determines whether the span has a simple backing.
			 *
			 * \return Returns true if ui32BackingRegion is a region.
			 **/
			bool															Backed() const { return ui32BackingRegion != MX_V_NO_REGION; }

			/**
			 * Gets the number of addresses in the span.
			 *
			 * \return Returns the number of addresses (UINT64_MAX for a span covering every address).
			 **/
			uint64_t														Size() const { return ui64Last - ui64First == UINT64_MAX ? UINT64_MAX : ui64Last - ui64First + 1; }
		};

		/** Where a part of a backing region was seen mapped. */
		struct MX_SEEN {
			uint64_t														ui64Backing = 0;										/**< The first backing address. */
			uint64_t														ui64Address = 0;										/**< The address it was seen at. */
			uint64_t														ui64Size = 0;											/**< The number of addresses. */
			uint64_t														ui64When = 0;											/**< When it was last seen (larger is later). */
		};

		/** What has been seen of a backing region. */
		struct MX_HISTORY {
			uint64_t														ui64Lo = UINT64_MAX;									/**< The lowest address it was seen at. */
			uint64_t														ui64Hi = 0;												/**< The highest address it was seen at (inclusive). */
			uint64_t														ui64Window = 0;											/**< The size of its smallest switchable window (a power of 2), or 0. */
			std::vector<MX_SEEN>											vSeen;													/**< Where its parts were seen. */
		};


		// == Functions.
		/**
		 * Replaces the spans with what is mapped now and remembers what was seen.
		 *
		 * \param _vSpans The spans, sorted by address and not overlapping.
		 * \return Returns true if the spans changed.
		 **/
		bool																SetSpans( const std::vector<MX_SPAN> &_vSpans );

		/**
		 * Forgets the spans (keeping what was seen).
		 *
		 * \return Returns true if there were spans.
		 **/
		bool																ClearSpans();

		/**
		 * Gets the spans.
		 *
		 * \return Returns the spans, sorted by address.
		 **/
		const std::vector<MX_SPAN> &										Spans() const { return m_vSpans; }

		/**
		 * Finds the span containing an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the span, or nullptr.
		 **/
		const MX_SPAN *														SpanAt( uint64_t _ui64Address ) const;

		/**
		 * Gets the bank (mapping) seen at an address.
		 *
		 * \param _ui64Address The address.
		 * \return Returns the bank number, or CDisasmSource::MX_SV_NO_BANK if the address has no simple backing.
		 **/
		uint32_t															BankAt( uint64_t _ui64Address ) const;

		/**
		 * Finds the backing storage of an address.
		 *
		 * \param _ui64Address The address.
		 * \param _ui32Region Receives the backing region.
		 * \param _ui64Backing Receives the backing address.
		 * \return Returns true if the address has a simple backing.
		 **/
		bool																BackingOf( uint64_t _ui64Address, uint32_t &_ui32Region, uint64_t &_ui64Backing ) const;

		/**
		 * Gets what has been seen of a backing region.
		 *
		 * \param _ui32Region The backing region.
		 * \return Returns the history, or nullptr if the region was never seen.
		 **/
		const MX_HISTORY *													History( uint32_t _ui32Region ) const;

		/**
		 * Gets every backing region seen, with its history.
		 *
		 * \return Returns the histories by region.
		 **/
		const std::map<uint32_t, MX_HISTORY> &								Histories() const { return m_mHistory; }

		/**
		 * Finds where a backing address was last seen mapped.
		 *
		 * \param _ui32Region The backing region.
		 * \param _ui64Backing The backing address.
		 * \param _ui64Address Receives the address.
		 * \return Returns true if the backing address was seen.
		 **/
		bool																LastSeenAt( uint32_t _ui32Region, uint64_t _ui64Backing, uint64_t &_ui64Address ) const;

		/**
		 * Gets the bank number of a mapping.
		 *
		 * \param _ui32Region The backing region.
		 * \param _ui64Delta The backing address minus the address (modulo 2^64).
		 * \return Returns the bank number (never CDisasmSource::MX_SV_NO_BANK).
		 **/
		static uint32_t														BankId( uint32_t _ui32Region, uint64_t _ui64Delta );

		/**
		 * Gets the largest power of 2 (at most 2^63) that divides a value.
		 *
		 * \param _ui64Value The value (0 gives 2^63).
		 * \return Returns the power of 2.
		 **/
		static uint64_t														LowBit( uint64_t _ui64Value ) { return _ui64Value ? (_ui64Value & (~_ui64Value + 1)) : (1ULL << 63); }

		/**
		 * Gets the largest power of 2 not above a value.
		 *
		 * \param _ui64Value The value (at least 1).
		 * \return Returns the power of 2.
		 **/
		static uint64_t														FloorPow2( uint64_t _ui64Value );


	protected :
		// == Members.
		/** The spans mapped now. */
		std::vector<MX_SPAN>												m_vSpans;
		/** What has been seen of each backing region. */
		std::map<uint32_t, MX_HISTORY>										m_mHistory;
		/** The number of times spans were set (the clock of MX_SEEN::ui64When). */
		uint64_t															m_ui64Clock = 0;


		// == Functions.
		/**
		 * Remembers a backed span.
		 *
		 * \param _sSpan The span.
		 **/
		void																Remember( const MX_SPAN &_sSpan );
	};

}	// namespace mx
