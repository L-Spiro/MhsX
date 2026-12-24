#pragma once

#include "MXPeControls.h"
#include "MXPeObject.h"

namespace mx {

	/**
	 * The Overview page of a PE file: a scrolling page of tiles (summary, version information, hashes), a map of the file's layout,
	 *	and expandable quick-analysis cards (security flags, imports and exports, the signature, and validation results).
	 **/
	class CPeOverviewPage : public CPeControl {
	public :
		CPeOverviewPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Functions.
		/**
		 * Fills the page from a PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \return Returns true if the page was filled.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject );

		/**
		 * Builds the whole page as text (for copying).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;


	protected :
		// == Enumerations.
		/** The kinds of blocks on the page. */
		enum MX_BLOCK_TYPE : uint32_t {
			MX_BT_HEADING,												/**< A heading. */
			MX_BT_TILES,												/**< A grid of tiles. */
			MX_BT_CONTROL,												/**< A full-width control (the layout bar). */
			MX_BT_EXPANDERS,											/**< A stack of expanders. */
		};


		// == Types.
		/** A block on the page. */
		struct MX_BLOCK {
			MX_BLOCK_TYPE												btType = MX_BT_HEADING;					/**< The kind of block. */
			CSecureWString												swsText;								/**< The heading text. */
			std::vector<CPeControl *>									vControls;								/**< The controls in the block (owned by the page as children). */
			std::vector<bool>											vWide;									/**< For tiles, true if a tile takes a whole row. */
			int															iY = 0;									/**< The top of the block in content coordinates (set by Layout()). */
		};

		/** A badge under the title. */
		struct MX_BADGE {
			CSecureWString												swsText;								/**< The text. */
			MX_STATUS													sStatus = MX_S_NONE;					/**< The color of the badge (MX_S_NONE for the default). */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The blocks. */
		std::vector<MX_BLOCK>											m_vBlocks;
		/** The title (the file name). */
		CSecureWString													m_swsTitle;
		/** The subtitle (the full path). */
		CSecureWString													m_swsSubtitle;
		/** The badges under the title. */
		std::vector<MX_BADGE>											m_vBadges;
		/** The next ID given to a child control. */
		WORD															m_wNextId = 100;


		// == Functions.
		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Removes all blocks and destroys their controls.
		 **/
		void															Clear();

		/**
		 * Adds a heading block.
		 *
		 * \param _swsText The heading.
		 **/
		void															AddHeading( const CSecureWString &_swsText );

		/**
		 * Adds a tile to the last block (a new tile block is started if the last block is not one).
		 *
		 * \param _swsLabel The label.
		 * \param _swsValue The value.
		 * \param _swsNote The note, or an empty string.
		 * \param _sStatus The status of the note.
		 * \param _bWide If true, the tile takes a whole row.
		 **/
		void															AddTile( const CSecureWString &_swsLabel, const CSecureWString &_swsValue,
			const CSecureWString &_swsNote = CSecureWString(), MX_STATUS _sStatus = MX_S_NONE, bool _bWide = false );

		/**
		 * Adds an expander to the last block (a new expander block is started if the last block is not one).
		 *
		 * \param _swsTitle The title.
		 * \param _swsSummary The summary.
		 * \param _sStatus The status of the summary.
		 * \param _vLines The lines.
		 **/
		void															AddExpander( const CSecureWString &_swsTitle, const CSecureWString &_swsSummary, MX_STATUS _sStatus,
			const std::vector<CPeExpander::MX_LINE> &_vLines );

		/**
		 * Adds the summary tiles.
		 **/
		void															BuildSummary();

		/**
		 * Adds the version-information tiles.
		 **/
		void															BuildVersion();

		/**
		 * Adds the hash tiles.
		 **/
		void															BuildHashes();

		/**
		 * Adds the file-layout bar.
		 **/
		void															BuildLayout();

		/**
		 * Adds the quick-analysis expanders.
		 **/
		void															BuildAnalysis();

		/**
		 * Gets the top of the first block (below the title, subtitle, and badges).
		 *
		 * \return Returns the top of the first block in content coordinates.
		 **/
		int																HeaderBottom() const;

		/**
		 * Gets the width of the content area (the client width without the margins, capped for readability).
		 *
		 * \return Returns the width of the content area.
		 **/
		int																ContentWidth() const;

		/**
		 * Gets the name of the machine type.
		 *
		 * \param _ui16Machine The machine type.
		 * \return Returns the name.
		 **/
		static CSecureWString											MachineName( uint16_t _ui16Machine );

		/**
		 * Gets the name of a subsystem.
		 *
		 * \param _ui16Subsystem The subsystem.
		 * \return Returns the name.
		 **/
		static CSecureWString											SubsystemName( uint16_t _ui16Subsystem );

		/**
		 * Gets the name of a data directory.
		 *
		 * \param _ui32Dir The data directory.
		 * \return Returns the name.
		 **/
		static CSecureWString											DirectoryName( uint32_t _ui32Dir );

		/**
		 * Describes the kind of file (DLL, driver, executable, etc.).
		 *
		 * \return Returns the description.
		 **/
		CSecureWString													FileKind() const;

		/**
		 * Guesses the compiler or linker that built the file.
		 *
		 * \param _swsNote Receives a note (such as a packer), or an empty string.
		 * \param _sStatus Receives the status of the note.
		 * \return Returns the guess.
		 **/
		CSecureWString													Toolchain( CSecureWString &_swsNote, MX_STATUS &_sStatus ) const;

		/**
		 * Describes a validation finding.
		 *
		 * \param _vfFinding The finding.
		 * \return Returns the description.
		 **/
		CSecureWString													FindingText( const CPeObject::MX_VALIDATION_FINDING &_vfFinding ) const;

		/**
		 * Gets the name of a section as UTF-16.
		 *
		 * \param _sIdx The index of the section.
		 * \return Returns the name.
		 **/
		CSecureWString													SectionNameW( size_t _sIdx ) const;

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

		/**
		 * Called after scrolling.
		 **/
		virtual void													Scrolled() override { Layout(); }

		/**
		 * WM_SIZE.
		 **/
		virtual LSW_HANDLED												Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;

		/**
		 * WM_GETDLGCODE.
		 **/
		virtual WORD													GetDlgCode( WORD /*_wKey*/ ) override { return DLGC_WANTARROWS; }
	};

}	// namespace mx
