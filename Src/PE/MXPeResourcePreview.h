#pragma once

#include "MXPeControls.h"
#include "MXPeResourceFormats.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Draws a resource: icon and cursor renditions, bitmaps, text (with optional XML highlighting), a hex dump, a menu template, or a
	 *	dialog template.  Templates are drawn from their decoded structures; no window, dialog procedure, or module code is created or run.
	 *	Text and hex views scroll inside the control; the other views report the height they need.
	 **/
	class CPeResourcePreview : public CPeControl {
	public :
		CPeResourcePreview( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}
		~CPeResourcePreview();


		// == Enumerations.
		/** What is shown. */
		enum MX_MODE : uint32_t {
			MX_M_NONE,													/**< A message. */
			MX_M_IMAGES,												/**< Icon or cursor renditions. */
			MX_M_BITMAP,												/**< A DIB. */
			MX_M_TEXT,													/**< Text. */
			MX_M_HEX,													/**< A hex dump. */
			MX_M_MENU,													/**< A menu template. */
			MX_M_DIALOG,												/**< A dialog template. */
		};

		/** The backgrounds of image views. */
		enum MX_BACKGROUND : uint32_t {
			MX_B_CHECKER,												/**< A checkerboard that shows transparency. */
			MX_B_LIGHT,													/**< White. */
			MX_B_DARK,													/**< Dark gray. */
		};

		/** The zoom levels of image views. */
		enum MX_ZOOM : uint32_t {
			MX_Z_FIT,													/**< Fit the view. */
			MX_Z_100,													/**< Native size. */
			MX_Z_200,													/**< Twice the native size. */
		};


		// == Types.
		/** An icon or cursor rendition. */
		struct MX_RENDITION {
			std::shared_ptr<const std::vector<uint8_t>>					spData;										/**< The RT_ICON or RT_CURSOR payload (null if missing). */
			bool														bCursor = false;							/**< True for cursors. */
			uint32_t													ui32Width = 0;								/**< The width. */
			uint32_t													ui32Height = 0;								/**< The height. */
			uint16_t													ui16HotX = 0;								/**< The hotspot (cursors). */
			uint16_t													ui16HotY = 0;								/**< The hotspot (cursors). */
			uint16_t													ui16Id = 0;									/**< The resource ID. */
			bool														bMissing = false;							/**< True if the referenced image does not exist. */
		};


		// == Functions.
		/**
		 * Shows a message.
		 *
		 * \param _wsMessage The message.
		 **/
		void															SetNone( const std::wstring &_wsMessage );

		/**
		 * Shows icon or cursor renditions.
		 *
		 * \param _vRenditions The renditions.
		 **/
		void															SetImages( const std::vector<MX_RENDITION> &_vRenditions );

		/**
		 * Shows a DIB.
		 *
		 * \param _spData The RT_BITMAP payload.
		 **/
		void															SetBitmap( const std::shared_ptr<const std::vector<uint8_t>> &_spData );

		/**
		 * Shows text.
		 *
		 * \param _wsText The text.
		 * \param _bXml If true, XML syntax is highlighted.
		 **/
		void															SetText( const std::wstring &_wsText, bool _bXml );

		/**
		 * Shows a hex dump.
		 *
		 * \param _spData The bytes.
		 **/
		void															SetHex( const std::shared_ptr<const std::vector<uint8_t>> &_spData );

		/**
		 * Shows a menu template.
		 *
		 * \param _mMenu The menu.
		 **/
		void															SetMenu( const CPeResourceFormats::MX_MENU &_mMenu );

		/**
		 * Shows a dialog template.
		 *
		 * \param _dDialog The dialog.
		 **/
		void															SetDialog( const CPeResourceFormats::MX_DIALOG &_dDialog );

		/**
		 * Sets the background of image views.
		 *
		 * \param _ui32Background The background (MX_BACKGROUND).
		 **/
		void															SetBackground( uint32_t _ui32Background );

		/**
		 * Sets the zoom of image views.
		 *
		 * \param _ui32Zoom The zoom (MX_ZOOM).
		 **/
		void															SetZoom( uint32_t _ui32Zoom );

		/**
		 * Selects a rendition, a top-level menu, or a dialog control.
		 *
		 * \param _sIndex The index, or SIZE_MAX.
		 **/
		void															SetSelected( size_t _sIndex );

		/**
		 * Gets the selected rendition, top-level menu, or dialog control.
		 *
		 * \return Returns the index, or SIZE_MAX.
		 **/
		size_t															Selected() const { return m_sSelected; }

		/**
		 * Gets what is shown.
		 *
		 * \return Returns the mode (MX_MODE).
		 **/
		uint32_t														Mode() const { return m_ui32Mode; }

		/**
		 * Determines whether the view scrolls inside the control (text and hex views).
		 *
		 * \return Returns true for text and hex views.
		 **/
		bool															ScrollsInside() const { return m_ui32Mode == MX_M_TEXT || m_ui32Mode == MX_M_HEX; }

		/**
		 * Gets the height needed at a given width (image, bitmap, menu, and dialog views).
		 *
		 * \param _iWidth The width.
		 * \return Returns the height in pixels.
		 **/
		int																PreferredHeight( int _iWidth ) const;

		/**
		 * Gets the number of lines of a text or hex view.
		 *
		 * \return Returns the number of lines.
		 **/
		size_t															LineCount() const;

		/**
		 * Sets the function called when the user selects a rendition, a top-level menu, or a dialog control.
		 *
		 * \param _fFunc The function, which receives the index.
		 **/
		void															SetOnSelect( const std::function<void ( size_t )> &_fFunc ) { m_fOnSelect = _fFunc; }


	protected :
		// == Types.
		/** A segment of highlighted text. */
		struct MX_SPAN {
			size_t														sStart;										/**< The first character. */
			size_t														sLen;										/**< The number of characters. */
			uint8_t														ui8Kind;									/**< 0 text, 1 markup, 2 name, 3 attribute, 4 value, 5 comment. */
		};


		// == Members.
		/** What is shown (MX_MODE). */
		uint32_t														m_ui32Mode = MX_M_NONE;
		/** The message (MX_M_NONE). */
		std::wstring													m_wsMessage;
		/** The renditions (MX_M_IMAGES). */
		std::vector<MX_RENDITION>										m_vRenditions;
		/** The icons or cursors created for the renditions. */
		std::vector<HICON>												m_vIcons;
		/** The DIB or the hex bytes. */
		std::shared_ptr<const std::vector<uint8_t>>						m_spData;
		/** The DIB header. */
		CPeResourceFormats::MX_DIB_INFO									m_diDib;
		/** The lines of the text view. */
		std::vector<std::wstring>										m_vLines;
		/** True if XML is highlighted. */
		bool															m_bXml = false;
		/** For each line, true if it starts inside a comment. */
		std::vector<uint8_t>											m_vInComment;
		/** The menu. */
		CPeResourceFormats::MX_MENU										m_mMenu;
		/** The dialog. */
		CPeResourceFormats::MX_DIALOG									m_dDialog;
		/** The background (MX_BACKGROUND). */
		uint32_t														m_ui32Background = MX_B_CHECKER;
		/** The zoom (MX_ZOOM). */
		uint32_t														m_ui32Zoom = MX_Z_FIT;
		/** The selected rendition, top-level menu, or control. */
		size_t															m_sSelected = SIZE_MAX;
		/** The function called when the user selects something. */
		std::function<void ( size_t )>									m_fOnSelect;


		// == Functions.
		/**
		 * Releases the icons and resets the view.
		 *
		 * \param _ui32Mode The new mode.
		 **/
		void															Reset( uint32_t _ui32Mode );

		/**
		 * Computes the tiles of the renditions.
		 *
		 * \param _iWidth The width of the control.
		 * \param _vTiles Receives the tile of each rendition.
		 * \param _vImages Receives the image rectangle within each tile.
		 * \return Returns the height needed.
		 **/
		int																LayoutImages( int _iWidth, std::vector<LSW_RECT> &_vTiles, std::vector<LSW_RECT> &_vImages ) const;

		/**
		 * Gets the drawn size of an image.
		 *
		 * \param _ui32W The native width.
		 * \param _ui32H The native height.
		 * \param _iMaxW The widest the image may be.
		 * \param _bSingle True if only one image is shown.
		 * \param _iW Receives the width.
		 * \param _iH Receives the height.
		 **/
		void															DrawnSize( uint32_t _ui32W, uint32_t _ui32H, int _iMaxW, bool _bSingle, int &_iW, int &_iH ) const;

		/**
		 * Fills a rectangle with the image background.
		 *
		 * \param _hDc The device context.
		 * \param _rRect The rectangle.
		 **/
		void															FillBackground( HDC _hDc, const LSW_RECT &_rRect ) const;

		/**
		 * Gets the menu items shown in the popup of a top-level item.
		 *
		 * \param _sTop The index of the top-level item.
		 * \return Returns the indices of its direct children.
		 **/
		std::vector<size_t>												MenuChildren( size_t _sTop ) const;

		/**
		 * Gets the indices of the top-level menu items.
		 *
		 * \return Returns the indices.
		 **/
		std::vector<size_t>												MenuTops() const;

		/**
		 * Computes the layout of the dialog view.
		 *
		 * \param _iWidth The width of the control.
		 * \param _rFrame Receives the frame of the dialog.
		 * \param _rClient Receives the client area.
		 * \param _dScaleX Receives pixels per horizontal dialog unit.
		 * \param _dScaleY Receives pixels per vertical dialog unit.
		 * \param _iFontH Receives the font height to draw with.
		 **/
		void															LayoutDialog( int _iWidth, LSW_RECT &_rFrame, LSW_RECT &_rClient, double &_dScaleX, double &_dScaleY, int &_iFontH ) const;

		/**
		 * Gets the rectangle of a dialog control.
		 *
		 * \param _sIndex The control.
		 * \param _rClient The client area of the dialog.
		 * \param _dScaleX Pixels per horizontal dialog unit.
		 * \param _dScaleY Pixels per vertical dialog unit.
		 * \return Returns the rectangle.
		 **/
		LSW_RECT														ControlRect( size_t _sIndex, const LSW_RECT &_rClient, double _dScaleX, double _dScaleY ) const;

		/**
		 * Gets the lower-case class name of a dialog control.
		 *
		 * \param _sIndex The control.
		 * \return Returns the class name.
		 **/
		std::wstring													ControlClass( size_t _sIndex ) const;

		/**
		 * Draws the image views.
		 **/
		void															DrawImages( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Draws the bitmap view.
		 **/
		void															DrawBitmap( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Draws the text view.
		 **/
		void															DrawTextView( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Draws the hex view.
		 **/
		void															DrawHex( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Draws the menu view.
		 **/
		void															DrawMenu( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Draws the dialog view.
		 **/
		void															DrawDialog( HDC _hDc, const LSW_RECT &_rClient );

		/**
		 * Splits a line of XML into highlighted spans.
		 *
		 * \param _wsLine The line.
		 * \param _bInComment True if the line starts inside a comment; receives the state at its end.
		 * \return Returns the spans.
		 **/
		static std::vector<MX_SPAN>										XmlSpans( const std::wstring &_wsLine, bool &_bInComment );

		/**
		 * Removes the mnemonic ampersands from menu or control text.
		 *
		 * \param _wsText The text.
		 * \return Returns the text without single ampersands ("&&" becomes "&").
		 **/
		static std::wstring												StripMnemonic( const std::wstring &_wsText );

		/**
		 * Gets the height of a line of the text and hex views.
		 *
		 * \return Returns the height in pixels.
		 **/
		static int														LineHeight();

		/**
		 * Draws the control.
		 **/
		virtual void													Draw( HDC _hDc, const LSW_RECT &_rClient ) override;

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
