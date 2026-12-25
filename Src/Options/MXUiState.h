#pragma once

#include "../MXMhsX.h"
#include "../HexEditor/MXBookmarks.h"
#include "../HexEditor/MXInspector.h"
#include "../Strings/MXSecureWString.h"

#include <Docking/LSWDockable.h>
#include <LSONJson.h>
#include <MultiSplitter/LSWMultiSplitter.h>

#include <string>
#include <utility>
#include <vector>

namespace mx {

	struct MX_OPTIONS;

	/**
	 * Where the windows of MHS X are and how they are arranged (window positions, what is docked where, splitter sizes, which
	 *	dockables are open), plus settings of the windows that are saved with them (recent processes, and the Hex Editor's recent
	 *	files, Inspector settings, fonts, colors, and view settings).  Saved in the settings JSON file under "Ui", with everything
	 *	that belongs to the Hex Editor under "HexEditor".
	 **/
	class CUiState {
	public :
		// == Types.
		/** A dockable of a window. */
		struct MX_DOCKABLE {
			WORD															wId = 0;				/**< The control ID of the dockable. */
			bool															bOpen = true;			/**< Is it open? */
			bool															bFloating = false;		/**< Is it floating? */
			lsw::LSW_RECT													rWindow = lsw::LSW_RECT( 0, 0, 0, 0 );	/**< Its window rectangle when floating (screen coordinates). */
		};

		/** A window. */
		struct MX_WINDOW {
			bool															bValid = false;			/**< Was the window saved? */
			lsw::LSW_RECT													rNormal = lsw::LSW_RECT( 0, 0, 0, 0 );	/**< The window rectangle when not maximized or minimized. */
			bool															bMaximized = false;		/**< Is the window maximized? */
			bool															bHasLayout = false;		/**< Was the arrangement of the splitter saved? */
			lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE							lnLayout;				/**< The arrangement of the splitter. */
			std::vector<MX_DOCKABLE>										vDockables;				/**< The dockables. */


			// == Functions.
			/**
			 * Finds a saved dockable.
			 *
			 * \param _wId The control ID of the dockable.
			 * \return Returns the saved dockable, or nullptr.
			 **/
			const MX_DOCKABLE *												Dockable( WORD _wId ) const {
				for ( const auto & dThis : vDockables ) {
					if ( dThis.wId == _wId ) { return &dThis; }
				}
				return nullptr;
			}

			/**
			 * Determines whether a dockable should be open.
			 *
			 * \param _wId The control ID of the dockable.
			 * \param _bDefault Whether it is open when nothing was saved.
			 * \return Returns true if the dockable should be open.
			 **/
			bool															IsOpen( WORD _wId, bool _bDefault ) const {
				const MX_DOCKABLE * pdThis = Dockable( _wId );
				return pdThis ? pdThis->bOpen : _bDefault;
			}
		};

		/** A dockable that a window can have: its control ID and the dockable (nullptr if it is closed). */
		typedef std::pair<WORD, lsw::CDockable *>							MX_KNOWN_DOCKABLE;

		/** A font of the Hex Editor. */
		struct MX_SAVED_FONT {
			bool															bValid = false;			/**< Was the font saved? */
			std::wstring													wsFace;					/**< The face name. */
			int32_t															i32PointSize = 0;		/**< The size in points. */
			int32_t															i32Weight = FW_NORMAL;	/**< The weight. */
			uint8_t															ui8Italic = FALSE;		/**< Is it italic? */
			uint8_t															ui8Underline = FALSE;	/**< Is it underlined? */
			uint8_t															ui8StrikeOut = FALSE;	/**< Is it struck out? */
			uint8_t															ui8CharSet = DEFAULT_CHARSET;					/**< The character set. */
			uint8_t															ui8Quality = DEFAULT_QUALITY;					/**< The output quality. */
			uint8_t															ui8PitchAndFamily = FIXED_PITCH | FF_MODERN;	/**< The pitch and family. */
		};

		/** A color of the Hex Editor. */
		struct MX_SAVED_COLOR {
			std::wstring													wsName;					/**< The name of the color. */
			COLORREF														crFore = 0;				/**< The foreground color. */
			COLORREF														crBack = 0;				/**< The background color. */
		};

		/** A setting saved as a number: its name and its value. */
		typedef std::pair<std::string, double>								MX_SAVED_VALUE;

		/** The bookmarks of a file. */
		struct MX_FILE_BOOKMARKS {
			std::wstring													wsPath;					/**< The full path of the file. */
			std::vector<CBookmarks::MX_BOOKMARK>							vBookmarks;				/**< The bookmarks. */
		};

		/** The fonts, colors, and view settings of the Hex Editor. */
		struct MX_HEX_SETTINGS {
			bool															bValid = false;			/**< Were the settings saved? */
			std::vector<std::vector<MX_SAVED_VALUE>>						vStyles;				/**< The settings of each kind of view (CHexEditorControl::MX_EDIT_AS). */
			MX_SAVED_FONT													sfFixedRowFont;			/**< The font of the views with fixed rows. */
			MX_SAVED_FONT													sfTextViewFont;			/**< The font of the text views. */
			std::vector<MX_SAVED_COLOR>										vColors;				/**< The colors. */
		};


		// == Members.
		/** The MHS X main window. */
		MX_WINDOW															wMain;
		/** The Hex Editor. */
		MX_WINDOW															wHexEditor;
		/** The files most recently opened in the Hex Editor, most recent first. */
		std::vector<CSecureWString>											vRecentFiles;
		/** The fonts, colors, and view settings of the Hex Editor. */
		MX_HEX_SETTINGS														hsHexSettings;
		/** The bookmarks of files, most recently changed first. */
		std::vector<MX_FILE_BOOKMARKS>										vFileBookmarks;
		/** Were Inspector settings loaded? */
		bool																bHaveInspector = false;
		/** The Inspector settings. */
		CInspector::MX_SETTINGS												sInspector;
		/** The most recent files kept. */
		static constexpr size_t												MX_MAX_RECENT_FILES = 16;
		/** The most entries of a history list that are read. */
		static constexpr size_t												MX_MAX_HISTORY = 100;
		/** The most files whose bookmarks are kept. */
		static constexpr size_t												MX_MAX_BOOKMARK_FILES = 64;
		/** The most bookmarks kept for a file. */
		static constexpr size_t												MX_MAX_BOOKMARKS = 4096;


		// == Functions.
		/**
		 * Adds a file to the top of the recent files (moving it if it is already there).
		 *
		 * \param _wsPath The full path of the file.
		 **/
		void																AddRecentFile( const std::wstring &_wsPath );

		/**
		 * Removes a file from the recent files.
		 *
		 * \param _wsPath The full path of the file.
		 **/
		void																RemoveRecentFile( const std::wstring &_wsPath );

		/**
		 * Sets the bookmarks kept for a file (moving the file to the top of the list).  No bookmarks removes the file from the list.
		 *
		 * \param _wsPath The full path of the file.
		 * \param _vBookmarks The bookmarks.
		 **/
		void																SetFileBookmarks( const std::wstring &_wsPath, const std::vector<CBookmarks::MX_BOOKMARK> &_vBookmarks );

		/**
		 * Gets the bookmarks kept for a file.
		 *
		 * \param _wsPath The full path of the file.
		 * \return Returns the bookmarks or nullptr if none are kept for the file.
		 **/
		const std::vector<CBookmarks::MX_BOOKMARK> *						FileBookmarks( const std::wstring &_wsPath ) const;

		/**
		 * Saves the state as a "Ui" member of a JSON object.
		 *
		 * \param _peRoot The JSON object.
		 * \param _oOptions The options holding the recent processes and the Hex Editor's histories.
		 * \return Returns true if the state was added.
		 **/
		bool																Save( lson::CJson::LSON_ELEMENT * _peRoot, const MX_OPTIONS &_oOptions ) const;

		/**
		 * Loads the state from the "Ui" member of the root object of a JSON file.  Values that are missing keep their current values.
		 *
		 * \param _pjJson The JSON file.
		 * \param _oOptions Receives the recent processes and the Hex Editor's histories.
		 * \return Returns true if the state was found.
		 **/
		bool																Load( lson::CJson * _pjJson, MX_OPTIONS &_oOptions );

		/**
		 * Captures the state of a window: its position, the arrangement of its splitter, and which of its dockables are open, docked,
		 *	or floating (and where).
		 *
		 * \param _pwWindow The window.
		 * \param _pmsSplitter Its splitter, or nullptr.
		 * \param _vDockables The dockables the window can have.
		 * \param _wWindow Receives the state.
		 **/
		static void															CaptureWindow( lsw::CWidget * _pwWindow, const lsw::CMultiSplitter * _pmsSplitter,
			const std::vector<MX_KNOWN_DOCKABLE> &_vDockables, MX_WINDOW &_wWindow );

		/**
		 * Moves a window to its saved position (if the position is still on a monitor).  A window that was maximized is maximized
		 *	once it is shown.
		 *
		 * \param _pwWindow The window.
		 * \param _wWindow The saved state.
		 **/
		static void															RestorePlacement( lsw::CWidget * _pwWindow, const MX_WINDOW &_wWindow );

		/**
		 * Rearranges a window's splitter and dockables as saved.  The dockables that should be open must already exist.
		 *
		 * \param _pmsSplitter The splitter.
		 * \param _wWindow The saved state.
		 * \param _vFixed Widgets docked in the splitter that are not dockables (such as the main view).
		 * \param _vDockables The dockables the window can have.
		 **/
		static void															RestoreLayout( lsw::CMultiSplitter * _pmsSplitter, const MX_WINDOW &_wWindow,
			const std::vector<lsw::CWidget *> &_vFixed, const std::vector<MX_KNOWN_DOCKABLE> &_vDockables );


	protected :
		// == Functions.
		/**
		 * Saves a window.
		 *
		 * \param _wWindow The window.
		 * \param _sName The name of the JSON member.
		 * \param _peParent The JSON object to which to add it.
		 **/
		static void															SaveWindow( const MX_WINDOW &_wWindow, const std::string &_sName, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Adds the members of a window to a JSON object.
		 *
		 * \param _wWindow The window.
		 * \param _peWindow The JSON object.
		 **/
		static void															SaveWindowFields( const MX_WINDOW &_wWindow, lson::CJson::LSON_ELEMENT * _peWindow );

		/**
		 * Saves a list of strings as an array.
		 *
		 * \param _vList The strings.
		 * \param _sName The name of the JSON member.
		 * \param _peParent The JSON object to which to add it.
		 **/
		static void															SaveStrings( const std::vector<CSecureWString> &_vList, const std::string &_sName,
			lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Saves the settings of the symbol service.
		 *
		 * \param _peParent The JSON object to which to add them.
		 **/
		static void															SaveSymbols( lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Loads the settings of the symbol service.  Values that are missing keep their current values.
		 *
		 * \param _pjvParent The JSON object that holds the "Symbols" member.
		 * \param _pjcContainer The JSON container.
		 **/
		static void															LoadSymbols( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvParent, lson::CJsonContainer * _pjcContainer );

		/**
		 * Saves a font of the Hex Editor.
		 *
		 * \param _sfFont The font.
		 * \param _sName The name of the JSON member.
		 * \param _peParent The JSON object to which to add it.
		 **/
		static void															SaveFont( const MX_SAVED_FONT &_sfFont, const std::string &_sName, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Saves the fonts, colors, and view settings of the Hex Editor.
		 *
		 * \param _hsSettings The settings.
		 * \param _peParent The JSON object to which to add them.
		 **/
		static void															SaveHexSettings( const MX_HEX_SETTINGS &_hsSettings, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Saves the bookmarks of files.
		 *
		 * \param _vFiles The bookmarks of the files.
		 * \param _peParent The JSON object to which to add them.
		 **/
		static void															SaveFileBookmarks( const std::vector<MX_FILE_BOOKMARKS> &_vFiles, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Loads the bookmarks of files.
		 *
		 * \param _pjvArray The JSON array.
		 * \param _pjcContainer The JSON container.
		 * \param _vFiles Receives the bookmarks of the files.
		 * \return Returns true if the array was read.
		 **/
		static bool															LoadFileBookmarks( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvArray, lson::CJsonContainer * _pjcContainer,
			std::vector<MX_FILE_BOOKMARKS> &_vFiles );

		/**
		 * Reads a member of a JSON object that holds an unsigned 64-bit number as a decimal string.
		 *
		 * \param _pjvObject The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sName The name of the member.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the member is a valid number.
		 **/
		static bool															GetU64String( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
			const std::string &_sName, uint64_t &_ui64Value );

		/**
		 * Saves a node of the arrangement of a splitter.
		 *
		 * \param _lnNode The node.
		 * \param _sName The name of the JSON member.
		 * \param _peParent The JSON object or array to which to add it.
		 **/
		static void															SaveNode( const lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE &_lnNode, const std::string &_sName,
			lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Saves the Inspector settings.
		 *
		 * \param _sSettings The settings.
		 * \param _peParent The JSON object to which to add them.
		 **/
		static void															SaveInspector( const CInspector::MX_SETTINGS &_sSettings, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Loads a window.
		 *
		 * \param _pjvWindow The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _wWindow Receives the window.
		 * \return Returns true if the window was loaded.
		 **/
		static bool															LoadWindow( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvWindow, lson::CJsonContainer * _pjcContainer,
			MX_WINDOW &_wWindow );

		/**
		 * Loads a node of the arrangement of a splitter.
		 *
		 * \param _pjvNode The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _lnNode Receives the node.
		 * \param _sDepth How deep the node is (deeply nested data is refused).
		 * \return Returns true if the node was loaded.
		 **/
		static bool															LoadNode( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvNode, lson::CJsonContainer * _pjcContainer,
			lsw::CMultiSplitter::LSW_MS_LAYOUT_NODE &_lnNode, size_t _sDepth );

		/**
		 * Loads the Inspector settings.
		 *
		 * \param _pjvInspector The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sSettings Receives the settings.
		 * \return Returns true if the settings were loaded.
		 **/
		static bool															LoadInspector( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvInspector, lson::CJsonContainer * _pjcContainer,
			CInspector::MX_SETTINGS &_sSettings );

		/**
		 * Loads a list of strings from an array member of a JSON object.  Empty strings are skipped.
		 *
		 * \param _pjvObject The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sName The name of the member.
		 * \param _vList Receives the strings.
		 * \param _sMax The most strings read.
		 * \return Returns true if the member is an array.
		 **/
		static bool															LoadStrings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
			const std::string &_sName, std::vector<CSecureWString> &_vList, size_t _sMax );

		/**
		 * Loads a font of the Hex Editor.
		 *
		 * \param _pjvFont The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sfFont Receives the font.
		 * \return Returns true if the font was loaded.
		 **/
		static bool															LoadFont( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvFont, lson::CJsonContainer * _pjcContainer,
			MX_SAVED_FONT &_sfFont );

		/**
		 * Loads the fonts, colors, and view settings of the Hex Editor.
		 *
		 * \param _pjvSettings The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _hsSettings Receives the settings.
		 * \return Returns true if the settings were loaded.
		 **/
		static bool															LoadHexSettings( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvSettings, lson::CJsonContainer * _pjcContainer,
			MX_HEX_SETTINGS &_hsSettings );

		/**
		 * Reads a number member of a JSON object.
		 *
		 * \param _pjvObject The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sName The name of the member.
		 * \param _dValue Receives the value.
		 * \return Returns true if the member is a number.
		 **/
		static bool															GetNumber( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
			const std::string &_sName, double &_dValue );

		/**
		 * Reads a true/false member of a JSON object.
		 *
		 * \param _pjvObject The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _sName The name of the member.
		 * \param _bValue Receives the value.
		 * \return Returns true if the member is true or false.
		 **/
		static bool															GetBool( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
			const std::string &_sName, bool &_bValue );

		/**
		 * Reads a string value.
		 *
		 * \param _jvValue The JSON value.
		 * \param _pjcContainer The JSON container.
		 * \param _wsValue Receives the value.
		 * \return Returns true if the value is a string.
		 **/
		static bool															GetString( const lson::CJsonContainer::LSON_JSON_VALUE &_jvValue, lson::CJsonContainer * _pjcContainer,
			std::wstring &_wsValue );

		/**
		 * Adds a rectangle to a JSON object (as Left, Top, Right, and Bottom).
		 *
		 * \param _rRect The rectangle.
		 * \param _peParent The JSON object.
		 **/
		static void															SaveRect( const lsw::LSW_RECT &_rRect, lson::CJson::LSON_ELEMENT * _peParent );

		/**
		 * Reads a rectangle from a JSON object (Left, Top, Right, and Bottom).
		 *
		 * \param _pjvObject The JSON object.
		 * \param _pjcContainer The JSON container.
		 * \param _rRect Receives the rectangle.
		 * \return Returns true if the rectangle was read.
		 **/
		static bool															LoadRect( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObject, lson::CJsonContainer * _pjcContainer,
			lsw::LSW_RECT &_rRect );

		/**
		 * Determines whether enough of a window rectangle is on a monitor for the window to be put there.
		 *
		 * \param _rRect The window rectangle (screen coordinates).
		 * \return Returns true if the rectangle has a reasonable size and its title area is on a monitor.
		 **/
		static bool															IsOnScreen( const lsw::LSW_RECT &_rRect );
	};

}	// namespace mx
