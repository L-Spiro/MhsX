#pragma once

#include "../MXMhsX.h"
#include "../Strings/MXSecureWString.h"
#include "../Utilities/MXUtilities.h"
#include <vector>

namespace mx {

	enum MX_OPEN_PROC {
		MX_OP_SHOW_PATH					= (1 << 0),
		MX_OP_SHOW_WINDOWS				= (1 << 1),
		MX_OP_SHOW_CHILDWINDOWS			= (1 << 2),
		MX_OP_SHOW_PARENT				= (1 << 3),
		MX_OP_SHOW_X86					= (1 << 4),
		MX_OP_SHOW_ALL					= MX_OP_SHOW_PATH | MX_OP_SHOW_WINDOWS | MX_OP_SHOW_CHILDWINDOWS | MX_OP_SHOW_PARENT | MX_OP_SHOW_X86,

		MX_OP_TITLE_BAR_PROC_NAME		= (1 << 5),
		MX_OP_TITLE_BAR_PROC_ID			= (1 << 6),
		MX_OP_TITLE_BAR_X86_FLAG		= (1 << 7),
		MX_OP_TITLE_BAR_RANDOM			= (1 << 8),
		MX_OP_TITLE_BAR_ALL				= (MX_OP_TITLE_BAR_PROC_NAME | MX_OP_TITLE_BAR_PROC_ID | MX_OP_TITLE_BAR_X86_FLAG | MX_OP_TITLE_BAR_RANDOM),
	};

	/** What to do about the Disassembler when Emulation View starts on a large system (MX_OPTIONS::ui32EmuDisasm). */
	enum MX_EMULATION_DISASSEMBLY : uint32_t {
		MX_ED_ASK						= 0,							/**< Ask. */
		MX_ED_OPEN						= 1,							/**< Open it without asking. */
		MX_ED_DONT_OPEN					= 2,							/**< Do not open it, and do not ask. */
	};

	struct MX_OPTIONS {
		class CMemHack *				pmhMemHackObj;

		// General.
		DWORD							dwFoundAddressRefresh			= 10;
		DWORD							dwMainRefresh					= 10;
		DWORD							dwLockedRefresh					= 1000;
		DWORD							dwExpressionRefresh				= 100;
		BOOL							bDataTypesAsCodeNames			= TRUE;
		BOOL							bDataTypeSizes					= TRUE;
		BOOL							bDataTypeRanges					= TRUE;
		BOOL							bUse0x							= TRUE;
		BOOL							bUse0o							= FALSE;
		BOOL							bShortEnums						= TRUE;

		// Open-process settings.
		DWORD							dwOpenProc						= (MX_OP_SHOW_ALL | MX_OP_TITLE_BAR_ALL) & ~MX_OP_TITLE_BAR_RANDOM;
		/** If TRUE, when the current process closes, it is searched for (by path or by file name) and automatically re-attached when it re-opens. */
		BOOL							bAutoReattach					= FALSE;

		// Search settings.
		BOOL							bMemImage						= TRUE;
		BOOL							bMemPrivate						= TRUE;
		BOOL							bMemMapped						= TRUE;
		INT								iThreadPriority					= THREAD_PRIORITY_NORMAL;
		UINT64							ui64BufferSize					= 4 * 1024 * 1024;
		BOOL							bPreCache						= TRUE;
		BOOL							bPostFlush						= TRUE;
		BOOL							bPauseTarget					= FALSE;
		BOOL							bUseEpsilon						= TRUE;
		BOOL							bSmartEpsilon					= TRUE;
		DOUBLE							dEpsilon						= EE_FLOAT16_EPSILON;			// (0.0009765625)
		UINT32							ui32Alignment					= alignof( uint32_t );
		BOOL							bAligned						= TRUE;

		BOOL							bMatchCase						= FALSE;
		BOOL							bWholeWord						= FALSE;
		BOOL							bIsHex							= FALSE;
		BOOL							bResolveEscapes					= TRUE;
		BOOL							bWildcard						= FALSE;
		BOOL							bLingIgnoreCase					= FALSE;
		BOOL							bLingIgnoreDiacritic			= FALSE;
		BOOL							bIgnoreKana						= FALSE;
		BOOL							bIgnoreNoSpace					= FALSE;
		BOOL							bIgnoreSymbols					= FALSE;
		BOOL							bIgnoreWidth					= FALSE;

		BOOL							bRegexSingleLine				= FALSE;
		BOOL							bRegexMultiLine					= FALSE;
		BOOL							bRegexExtended					= TRUE;
		BOOL							bRegexFindLongest				= FALSE;
		BOOL							bRegexNegateSingleLine			= TRUE;

		UINT32							uiRegexFlavor					= CUtilities::MX_RF_ONIGURUMA;
		UINT32							bsByteswap						= CUtilities::MX_BS_NONE;

		CSecureWString					wsFromText;
		CSecureWString					wsToText;
		std::vector<CSecureWString>		vFromHistory;
		std::vector<CSecureWString>		vToHistory;

		

		CSecureWString					wsLastFoundAddressSaveFile;
		CSecureWString					wsLastFoundAddressSaveDirectory;

		std::vector<CSecureWString>		vEditDescriptionHistory;
		std::vector<CSecureWString>		vEditCurValHistory;
		std::vector<CSecureWString>		vEditArrayLengthHistory;
		std::vector<CSecureWString>		vEditArrayStrideHistory;
		std::vector<CSecureWString>		vEditLockedLeftHistory;
		std::vector<CSecureWString>		vEditLockedRightHistory;

		std::vector<CSecureWString>		vAddValDescriptionHistory;
		std::vector<CSecureWString>		vAddValAddrHistory;
		LPARAM							lpAddValLastType				= -1;
		LPARAM							lpAddValLastCodePage			= -1;

		std::vector<CSecureWString>		vMoveAddrSourceHistory;
		std::vector<CSecureWString>		vMoveAddrTargetHistory;
		std::vector<CSecureWString>		vMoveAddrByHistory;
		std::vector<COLORREF>			vEditColorHistory;

		/** What to do about the Disassembler when Emulation View starts on a large system, for every system (MX_EMULATION_DISASSEMBLY). */
		uint32_t						ui32EmuDisasm					= MX_ED_ASK;
		/** Answers remembered for single systems: L'1' (open) or L'0' (do not open) followed by the signature of the system's processors. */
		std::vector<CSecureWString>		vEmuDisasmSystems;

		std::vector<CSecureWString>		vProcessHistory;

		struct MX_HEX_EDITOR {
			CSecureWString				wsLastOpenFileDirectory;

			std::vector<CSecureWString>	vGoToHistory;
			std::vector<CSecureWString>	vLineSpacingHistory;
			std::vector<CSecureWString>	vLineWidthHistory;
			std::vector<CSecureWString>	vGroupWidthHistory;
			std::vector<CSecureWString>	vDivisionLinesHistory;
			std::vector<CSecureWString>	vDivisionOffsetHistory;

			uint32_t					ui32StatusPosFmt				= 2;
			uint32_t					ui32StatusSizeFmt				= 1;
			bool						bStatusSizeCommas				= true;
			uint32_t					ui32StatusSelFmt				= 2;
			uint32_t					ui32StatusValueFmt				= 2;
		}								heHexEditorOptions;
	};

	struct MX_FLOAT_STUDIO_OPTIONS {
		int								iFloatStudioRoundMode			= FE_TONEAREST;
		CSecureWString					wsFormatText;
		std::vector<CSecureWString>		vFloatStudioFormatHistory;
	};

}	// namespace mx
