#pragma once

#include "../Disassembler/MXDisasmArch.h"
#include "../Disassembler/MXDisasmInterfaces.h"
#include "MXPeControls.h"
#include "MXPeDataControls.h"
#include "MXPeExceptions.h"
#include "MXPeObject.h"
#include "MXPeTls.h"

#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace mx {

	/**
	 * The Disassembly page: what the disassembler can do with the file, the places where code starts (the entry point, TLS callbacks,
	 *	exported functions, the functions of the exception table, and the executable sections), and a preview of the code at the selected
	 *	place, decoded straight from the file.  The selected place can be opened in the disassembler (which analyzes the whole file) or in
	 *	Deus Hex Machina.
	 **/
	class CPeDisassemblyPage : public CPeControl {
	public :
		CPeDisassemblyPage( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent ) :
			CPeControl( _wlLayout, _pwParent ) {}


		// == Enumerations.
		/** The actions offered for the selected place. */
		enum MX_ACTIONS : uint32_t {
			MX_A_DISASSEMBLE,											/**< Open the place in the disassembler (marking a function there if the analysis finds no code). */
			MX_A_DISASSEMBLE_SECTION,									/**< Open the start of a section in the disassembler. */
			MX_A_OPEN_IN_HEX,											/**< Open the bytes of the place in Deus Hex Machina. */
		};

		/** The kinds of places. */
		enum MX_KINDS : uint32_t {
			MX_K_ENTRY,													/**< The entry point. */
			MX_K_TLS,													/**< A TLS callback. */
			MX_K_EXPORT,												/**< An exported function. */
			MX_K_FUNCTION,												/**< A function of the exception table. */
			MX_K_SECTION,												/**< The start of an executable section. */
		};

		/** The IDs of the children. */
		enum MX_CHILD_IDS : WORD {
			MX_CI_SUMMARY												= 100,
			MX_CI_FILTER,
			MX_CI_PLACES,
			MX_CI_DISASSEMBLE,
			MX_CI_OPEN_IN_HEX,
			MX_CI_COPY,
			MX_CI_PREVIEW,
		};

		/** Limits. */
		enum MX_LIMITS : uint32_t {
			MX_L_PREVIEW_BYTES											= 0x800,					/**< The most bytes decoded for the preview. */
			MX_L_PREVIEW_LINES											= 64,						/**< The most instructions in the preview. */
		};


		// == Types.
		/** A place where code starts. */
		struct MX_PLACE {
			CSecureWString												swsName;									/**< The name. */
			uint32_t													ui32Kind = MX_K_ENTRY;						/**< The kind (MX_KINDS). */
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			uint32_t													ui32Size = 0;								/**< The size of the code if known (functions and sections), or 0. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			bool														bFile = false;								/**< True if the place has a file offset. */
			size_t														sSection = SIZE_MAX;						/**< The section, or SIZE_MAX. */
			bool														bCode = false;								/**< True if the section is executable. */
		};


		// == Functions.
		/**
		 * Fills the page from a PE file.
		 *
		 * \param _poPeObject The PE file, which must remain valid while the page exists.
		 * \param _ptTls The TLS directory of the file (for its callbacks), or nullptr.
		 * \param _peExceptions The exception table of the file (for its functions), or nullptr.
		 * \return Returns true if the page was filled.
		 **/
		bool															SetPeObject( const CPeObject * _poPeObject, const CPeTls * _ptTls, const CPeExceptions * _peExceptions );

		/**
		 * Gets the places where code starts.
		 *
		 * \return Returns the places.
		 **/
		const std::vector<MX_PLACE> &									Places() const { return m_vPlaces; }

		/**
		 * Gets the selected place.
		 *
		 * \return Returns the index of the selected place, or SIZE_MAX.
		 **/
		size_t															SelectedPlace() const { return m_sSel; }

		/**
		 * Selects a place.
		 *
		 * \param _sIdx The index of the place, or SIZE_MAX.
		 * \param _bNotify If true, the selection callback is called when the selection changes.
		 **/
		void															SetSelectedPlace( size_t _sIdx, bool _bNotify );

		/**
		 * Determines whether the disassembler decodes the machine of the file.
		 *
		 * \return Returns true for x86 and x86-64 files.
		 **/
		bool															Supported() const { return m_upArch != nullptr; }

		/**
		 * Determines whether the disassembler decodes the code of a machine.
		 *
		 * \param _ui16Machine The machine (IMAGE_FILE_MACHINE_*).
		 * \return Returns the instruction set (MX_DIS_ARCHITECTURE), or MX_DA_UNKNOWN.
		 **/
		static uint32_t													ArchitectureOf( uint16_t _ui16Machine );

		/**
		 * Builds the page as text (the summary, the places, and the preview).
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													ToText() const;

		/**
		 * Builds the preview as text.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													PreviewText() const;

		/**
		 * Gets the text for the status bar.
		 *
		 * \return Returns the text.
		 **/
		CSecureWString													StatusText() const;

		/**
		 * Sets the function called when an action button is clicked.
		 *
		 * \param _fFunc The function, which receives the action (MX_ACTIONS), the file offset, and the number of bytes.
		 **/
		void															SetOnAction( const std::function<void ( uint32_t, uint64_t, uint64_t )> &_fFunc ) { m_fOnAction = _fFunc; }

		/**
		 * Sets the function called when the selected place changes.
		 *
		 * \param _fFunc The function.
		 **/
		void															SetOnSelChanged( const std::function<void ()> &_fFunc ) { m_fOnSelChanged = _fFunc; }

		/**
		 * Gets the name of a kind of place.
		 *
		 * \param _ui32Kind The kind (MX_KINDS).
		 * \return Returns the name.
		 **/
		static CSecureWString											KindName( uint32_t _ui32Kind );


	protected :
		// == Types.
		/** Names of addresses for the preview. */
		class CNames : public CDisasmSymbols {
		public :
			/**
			 * Gets the name of an address.
			 *
			 * \param _ui64Address The address.
			 * \param _swsName Receives the name.
			 * \param _i64Offset Receives the offset from the named address (always 0).
			 * \return Returns true if the address has a name.
			 **/
			virtual bool												AddressToSymbol( uint64_t _ui64Address, CSecureWString &_swsName, int64_t &_i64Offset ) const override {
				const auto aIt = mNames.find( _ui64Address );
				if ( aIt == mNames.end() ) { return false; }
				_swsName = aIt->second;
				_i64Offset = 0;
				return true;
			}


			// == Members.
			/** The names by virtual address. */
			std::map<uint64_t, CSecureWString>							mNames;
		};

		/** A line of the preview. */
		struct MX_LINE {
			uint64_t													ui64Address = 0;							/**< The virtual address. */
			CSecureWString												swsBytes;									/**< The bytes in hexadecimal. */
			CSecureWString												swsText;									/**< The instruction. */
		};


		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPeObject = nullptr;
		/** The architecture of the file, or nullptr if the disassembler does not decode it. */
		std::unique_ptr<CDisasmArch>									m_upArch;
		/** The names of addresses. */
		CNames															m_nNames;
		/** The places. */
		std::vector<MX_PLACE>											m_vPlaces;
		/** The preview of the selected place. */
		std::vector<MX_LINE>											m_vPreview;
		/** The note under the preview. */
		CSecureWString													m_swsPreviewNote;
		/** The summary. */
		CPePropertyGrid *												m_ppgSummary = nullptr;
		/** The filter edit control. */
		CWidget *														m_pwFilter = nullptr;
		/** The table of places. */
		CPeTable *														m_ptPlaces = nullptr;
		/** The action buttons (Open in Disassembler, Open in Hex, Copy Listing). */
		CWidget *														m_pwButtons[3] = {};
		/** The preview. */
		CPeTable *														m_ptPreview = nullptr;
		/** The selected place, or SIZE_MAX. */
		size_t															m_sSel = SIZE_MAX;
		/** The number of places that match the filter. */
		size_t															m_sShown = 0;
		/** The text under the title. */
		CSecureWString													m_swsSubtitle;
		/** The title of the preview card. */
		CSecureWString													m_swsPreviewTitle;
		/** The card around the summary, in content coordinates. */
		LSW_RECT														m_rSummaryCard = {};
		/** The card around the filter and the places, in content coordinates. */
		LSW_RECT														m_rPlacesCard = {};
		/** The card around the preview, in content coordinates. */
		LSW_RECT														m_rPreviewCard = {};
		/** The top of the filter edit control, in content coordinates. */
		int																m_iFilterY = 0;
		/** The height of the filter edit control. */
		int																m_iFilterH = 0;
		/** The top of the title of the preview card, in content coordinates. */
		int																m_iPreviewTitleY = 0;
		/** The top of the note under the preview, in content coordinates. */
		int																m_iNoteY = 0;
		/** True if the action buttons are under the title of the preview card instead of to its right. */
		bool															m_bButtonsBelow = false;
		/** The function called when an action button is clicked. */
		std::function<void ( uint32_t, uint64_t, uint64_t )>			m_fOnAction;
		/** The function called when the selected place changes. */
		std::function<void ()>											m_fOnSelChanged;


		// == Functions.
		/**
		 * Creates the children.
		 *
		 * \return Returns true if every child was created.
		 **/
		bool															CreateChildren();

		/**
		 * Positions the children and updates the scrollable height.
		 **/
		void															Layout();

		/**
		 * Gathers the places where code starts and the names of addresses.
		 *
		 * \param _ptTls The TLS directory, or nullptr.
		 * \param _peExceptions The exception table, or nullptr.
		 **/
		void															GatherPlaces( const CPeTls * _ptTls, const CPeExceptions * _peExceptions );

		/**
		 * Fills the summary.
		 **/
		void															BuildSummary();

		/**
		 * Fills the table with the places that match the filter.
		 **/
		void															ApplyFilter();

		/**
		 * Decodes the code at the selected place and updates the buttons.
		 **/
		void															UpdatePreview();

		/**
		 * Gets the file range of a place: from the place to the end of its code (functions), its section's raw data, or one byte.
		 *
		 * \param _sIdx The index of the place.
		 * \param _ui64Offset Receives the file offset.
		 * \param _ui64Size Receives the number of bytes.
		 * \return Returns true if the place is in the file.
		 **/
		bool															FileRange( size_t _sIdx, uint64_t &_ui64Offset, uint64_t &_ui64Size ) const;

		/**
		 * Determines whether a section is executable.
		 *
		 * \param _sSection The index of the section.
		 * \return Returns true if the section can be executed or holds code.
		 **/
		bool															SectionIsCode( size_t _sSection ) const;

		/**
		 * Formats a virtual address with the digits of the file (8 or 16).
		 *
		 * \param _ui64Va The address.
		 * \return Returns the text.
		 **/
		CSecureWString													VaText( uint64_t _ui64Va ) const;

		/**
		 * Gets the width of the content area.
		 *
		 * \return Returns the width of the content area.
		 **/
		int																ContentWidth() const;

		/**
		 * Gets the height of the title and subtitle.
		 *
		 * \return Returns the top of the first card in content coordinates.
		 **/
		static int														HeaderBottom();

		/**
		 * Gets the width of a button that shows a given text.
		 *
		 * \param _pwButton The button.
		 * \return Returns the width in pixels.
		 **/
		int																ButtonWidth( const CWidget * _pwButton ) const;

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
		 * WM_COMMAND from a child.
		 **/
		virtual LSW_HANDLED												Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc ) override;

		/**
		 * WM_LBUTTONDOWN.
		 **/
		virtual LSW_HANDLED												LButtonDown( DWORD _dwVirtKeys, const POINTS &_pCursorPos ) override;

		/**
		 * WM_KEYDOWN.
		 **/
		virtual LSW_HANDLED												KeyDown( UINT _uiKeyCode, UINT _uiFlags ) override;
	};

}	// namespace mx
