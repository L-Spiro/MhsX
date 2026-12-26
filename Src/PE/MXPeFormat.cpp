#include "MXPeFormat.h"

#include "../Utilities/MXUtilities.h"
#include "MXPeStructs.h"

#include <algorithm>
#include <cmath>

namespace mx {

	// == Functions.

	/**
	 * Formats a number in hexadecimal.
	 *
	 * \param _ui64Value The number.
	 * \param _ui32Digits The minimum number of digits.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::Hex( uint64_t _ui64Value, uint32_t _ui32Digits ) {
		std::wstring wsTmp;
		CUtilities::ToHex( _ui64Value, wsTmp, _ui32Digits );
		return CSecureWString( wsTmp );
	}

	/**
	 * Formats a number in decimal with digit grouping.
	 *
	 * \param _ui64Value The number.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::Dec( uint64_t _ui64Value ) {
		const std::wstring wsDigits = std::to_wstring( _ui64Value );
		CSecureWString swsRet;
		for ( size_t I = 0; I < wsDigits.size(); ++I ) {
			if ( I && ((wsDigits.size() - I) % 3) == 0 ) { swsRet.push_back( L',' ); }
			swsRet.push_back( wsDigits[I] );
		}
		return swsRet;
	}

	/**
	 * Formats a non-negative number with a fixed number of decimals.
	 *
	 * \param _dValue The number.
	 * \param _ui32Decimals The number of decimals (0-6).
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::Fixed( double _dValue, uint32_t _ui32Decimals ) {
		if ( !(_dValue >= 0.0) ) { _dValue = 0.0; }
		_ui32Decimals = std::min<uint32_t>( _ui32Decimals, 6 );
		uint64_t ui64Scale = 1;
		for ( uint32_t I = 0; I < _ui32Decimals; ++I ) { ui64Scale *= 10; }
		const uint64_t ui64Scaled = uint64_t( std::llround( _dValue * double( ui64Scale ) ) );
		CSecureWString swsRet = Dec( ui64Scaled / ui64Scale );
		if ( _ui32Decimals ) {
			swsRet.push_back( L'.' );
			std::wstring wsFrac = std::to_wstring( ui64Scaled % ui64Scale );
			while ( wsFrac.size() < _ui32Decimals ) { wsFrac.insert( wsFrac.begin(), L'0' ); }
			swsRet += wsFrac;
		}
		return swsRet;
	}

	/**
	 * Formats a size in bytes, adding the size in KiB, MiB, or GiB when it is large ("1.21 KiB (1,234 bytes)").
	 *
	 * \param _ui64Bytes The size.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::SizeText( uint64_t _ui64Bytes ) {
		CSecureWString swsBytes = Dec( _ui64Bytes );
		swsBytes += (_ui64Bytes == 1) ? _DEC_WS_BB679D6B__byte : _DEC_WS_C1D51046__bytes;
		if ( _ui64Bytes < 1024 ) { return swsBytes; }
		CSecureWString swsRet;
		if ( _ui64Bytes < 1024ULL * 1024ULL ) {
			swsRet = Fixed( double( _ui64Bytes ) / 1024.0, 2 );
			swsRet += _DEC_WS_D154E251__KiB;
		}
		else if ( _ui64Bytes < 1024ULL * 1024ULL * 1024ULL ) {
			swsRet = Fixed( double( _ui64Bytes ) / (1024.0 * 1024.0), 2 );
			swsRet += _DEC_WS_D5D99EE3__MiB;
		}
		else {
			swsRet = Fixed( double( _ui64Bytes ) / (1024.0 * 1024.0 * 1024.0), 2 );
			swsRet += _DEC_WS_D84E1B35__GiB;
		}
		swsRet.push_back( L' ' );
		swsRet.push_back( L'(' );
		swsRet += swsBytes;
		swsRet.push_back( L')' );
		return swsRet;
	}

	/**
	 * Formats a size briefly ("168 B", "138.3 KiB", "2.5 MiB").
	 *
	 * \param _ui64Bytes The size.
	 * \param _ui32Decimals The number of decimals used for KiB and larger.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::SizeShort( uint64_t _ui64Bytes, uint32_t _ui32Decimals ) {
		CSecureWString swsRet;
		if ( _ui64Bytes < 1024 ) {
			swsRet = Dec( _ui64Bytes );
			swsRet += _DEC_WS_4C8F16E1__B;
		}
		else if ( _ui64Bytes < 1024ULL * 1024ULL ) {
			swsRet = Fixed( double( _ui64Bytes ) / 1024.0, _ui32Decimals );
			swsRet += _DEC_WS_D154E251__KiB;
		}
		else if ( _ui64Bytes < 1024ULL * 1024ULL * 1024ULL ) {
			swsRet = Fixed( double( _ui64Bytes ) / (1024.0 * 1024.0), _ui32Decimals );
			swsRet += _DEC_WS_D5D99EE3__MiB;
		}
		else {
			swsRet = Fixed( double( _ui64Bytes ) / (1024.0 * 1024.0 * 1024.0), _ui32Decimals );
			swsRet += _DEC_WS_D84E1B35__GiB;
		}
		return swsRet;
	}

	/**
	 * Appends a number padded with zeros.
	 *
	 * \param _swsText The text to which to append.
	 * \param _ui32Value The number.
	 * \param _ui32Width The minimum number of digits.
	 **/
	void CPeFormat::AppendPadded( CSecureWString &_swsText, uint32_t _ui32Value, uint32_t _ui32Width ) {
		std::wstring wsNum = std::to_wstring( _ui32Value );
		while ( wsNum.size() < _ui32Width ) { wsNum.insert( wsNum.begin(), L'0' ); }
		_swsText += wsNum;
	}

	/**
	 * Formats a version as major.minor.
	 *
	 * \param _ui32Major The major version.
	 * \param _ui32Minor The minor version.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::Version2( uint32_t _ui32Major, uint32_t _ui32Minor ) {
		CSecureWString swsRet = CSecureWString( std::to_wstring( _ui32Major ) );
		swsRet.push_back( L'.' );
		swsRet += std::to_wstring( _ui32Minor );
		return swsRet;
	}

	/**
	 * Formats a 64-bit version (two 32-bit halves) as a.b.c.d.
	 *
	 * \param _ui32Ms The high 32 bits.
	 * \param _ui32Ls The low 32 bits.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::Version4( uint32_t _ui32Ms, uint32_t _ui32Ls ) {
		CSecureWString swsRet = Version2( _ui32Ms >> 16, _ui32Ms & 0xFFFF );
		swsRet.push_back( L'.' );
		swsRet += Version2( _ui32Ls >> 16, _ui32Ls & 0xFFFF );
		return swsRet;
	}

	/**
	 * Formats bytes as lowercase hexadecimal with no separators.
	 *
	 * \param _pui8Bytes The bytes.
	 * \param _sLen The number of bytes.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::HexBytes( const uint8_t * _pui8Bytes, size_t _sLen ) {
		CSecureWString swsRet;
		for ( size_t I = 0; I < _sLen; ++I ) {
			const uint8_t ui8Hi = _pui8Bytes[I] >> 4, ui8Lo = _pui8Bytes[I] & 0xF;
			swsRet.push_back( wchar_t( ui8Hi < 10 ? L'0' + ui8Hi : L'a' + ui8Hi - 10 ) );
			swsRet.push_back( wchar_t( ui8Lo < 10 ? L'0' + ui8Lo : L'a' + ui8Lo - 10 ) );
		}
		return swsRet;
	}

	/**
	 * Converts a UNIX time stamp to text (UTC).
	 *
	 * \param _ui32Time The time stamp.
	 * \return Returns the text.
	 **/
	CSecureWString CPeFormat::DateText( uint32_t _ui32Time ) {
		ULARGE_INTEGER uiTime;
		uiTime.QuadPart = (uint64_t( _ui32Time ) + 11644473600ULL) * 10000000ULL;
		FILETIME ftTime;
		ftTime.dwLowDateTime = uiTime.LowPart;
		ftTime.dwHighDateTime = uiTime.HighPart;
		SYSTEMTIME stTime = {};
		if ( !::FileTimeToSystemTime( &ftTime, &stTime ) ) { return Hex( _ui32Time, 8 ); }
		CSecureWString swsRet;
		AppendPadded( swsRet, stTime.wYear, 4 );
		swsRet.push_back( L'-' );
		AppendPadded( swsRet, stTime.wMonth, 2 );
		swsRet.push_back( L'-' );
		AppendPadded( swsRet, stTime.wDay, 2 );
		swsRet.push_back( L' ' );
		AppendPadded( swsRet, stTime.wHour, 2 );
		swsRet.push_back( L':' );
		AppendPadded( swsRet, stTime.wMinute, 2 );
		swsRet.push_back( L':' );
		AppendPadded( swsRet, stTime.wSecond, 2 );
		swsRet += _DEC_WS_DA031403__UTC;
		return swsRet;
	}

	/**
	 * Gets the current time as a UNIX time stamp.
	 *
	 * \return Returns the current time.
	 **/
	uint64_t CPeFormat::NowUnix() {
		FILETIME ftNow;
		::GetSystemTimeAsFileTime( &ftNow );
		ULARGE_INTEGER uiNow;
		uiNow.LowPart = ftNow.dwLowDateTime;
		uiNow.HighPart = ftNow.dwHighDateTime;
		return uiNow.QuadPart / 10000000ULL - 11644473600ULL;
	}

	/**
	 * Converts UTF-8 text to UTF-16.
	 *
	 * \param _sText The UTF-8 text.
	 * \return Returns the UTF-16 text.
	 **/
	CSecureWString CPeFormat::Wide( const std::string &_sText ) {
		try {
			return CSecureWString( ee::CExpEval::StringToWString( _sText ) );
		}
		catch ( ... ) { return CSecureWString(); }
	}

	/**
	 * Joins two pieces of text with a separator.
	 *
	 * \param _swsA The first piece.
	 * \param _wcSep The separator character (a space is added after it).
	 * \param _swsB The second piece.
	 * \return Returns the joined text.
	 **/
	CSecureWString CPeFormat::Join( const CSecureWString &_swsA, wchar_t _wcSep, const CSecureWString &_swsB ) {
		if ( _swsA.empty() ) { return _swsB; }
		if ( _swsB.empty() ) { return _swsA; }
		CSecureWString swsRet = _swsA;
		swsRet.push_back( _wcSep );
		swsRet.push_back( L' ' );
		swsRet += _swsB;
		return swsRet;
	}

	/**
	 * Gets the name of the machine type.
	 *
	 * \param _ui16Machine The machine type.
	 * \return Returns the name.
	 **/
	CSecureWString CPeFormat::MachineName( uint16_t _ui16Machine ) {
		switch ( _ui16Machine ) {
			case MX_IMAGE_FILE_MACHINE_I386 : { return _DEC_WS_7D86C998_x86; }
			case MX_IMAGE_FILE_MACHINE_AMD64 : { return _DEC_WS_0D0B853A_x64; }
			case MX_IMAGE_FILE_MACHINE_ARM64 : { return _DEC_WS_125F3A9E_ARM64; }
			case MX_IMAGE_FILE_MACHINE_ARMNT : { return _DEC_WS_7FE6B363_ARM_Thumb_2; }
			case MX_IMAGE_FILE_MACHINE_ARM : { return _DEC_WS_0EF93C1E_ARM; }
			case MX_IMAGE_FILE_MACHINE_THUMB : { return _DEC_WS_D4F6FEDF_Thumb; }
			case MX_IMAGE_FILE_MACHINE_IA64 : { return _DEC_WS_85AA1E37_Itanium; }
			case MX_IMAGE_FILE_MACHINE_EBC : { return _DEC_WS_84D4DB58_EFI_byte_code; }
			case 0xA641 : { return _DEC_WS_0ACCD5EC_ARM64EC; }
			case 0xA64E : { return _DEC_WS_A017D732_ARM64X; }
			case 0x5064 : { return _DEC_WS_505CB79B_RISC_V_64; }
			case 0x5032 : { return _DEC_WS_C448E6EB_RISC_V_32; }
			case 0x6264 : { return _DEC_WS_1F7A267D_LoongArch64; }
			case MX_IMAGE_FILE_MACHINE_POWERPC : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_POWERPCFP : { return _DEC_WS_020A41E8_PowerPC; }
			case MX_IMAGE_FILE_MACHINE_R4000 : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_R3000 : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_R10000 : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_MIPS16 : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_MIPSFPU : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_MIPSFPU16 : {}	MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_WCEMIPSV2 : { return _DEC_WS_7FA8B4A9_MIPS; }
			case MX_IMAGE_FILE_MACHINE_ALPHA : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_ALPHA64 : { return _DEC_WS_1121166E_Alpha; }
			case MX_IMAGE_FILE_MACHINE_SH3 : {}			MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_SH3DSP : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_SH3E : {}		MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_SH4 : {}			MX_FALLTHROUGH
			case MX_IMAGE_FILE_MACHINE_SH5 : { return _DEC_WS_4AC7CFC4_SuperH; }
			default : { return _DEC_WS_AF10C6E0_Unknown__ + CPeFormat::Hex( _ui16Machine, 4 ) + CSecureWString( 1, L')' ); }
		}
	}

	/**
	 * Gets the name of a subsystem.
	 *
	 * \param _ui16Subsystem The subsystem.
	 * \return Returns the name.
	 **/
	CSecureWString CPeFormat::SubsystemName( uint16_t _ui16Subsystem ) {
		switch ( _ui16Subsystem ) {
			case MX_IMAGE_SUBSYSTEM_NATIVE : { return _DEC_WS_C7241881_Native; }
			case MX_IMAGE_SUBSYSTEM_WINDOWS_GUI : { return _DEC_WS_1F705DB2_Windows_GUI; }
			case MX_IMAGE_SUBSYSTEM_WINDOWS_CUI : { return _DEC_WS_730F68AE_Windows_console; }
			case MX_IMAGE_SUBSYSTEM_OS2_CUI : { return _DEC_WS_34F6975C_OS_2_console; }
			case MX_IMAGE_SUBSYSTEM_POSIX_CUI : { return _DEC_WS_5C695FCD_POSIX_console; }
			case MX_IMAGE_SUBSYSTEM_NATIVE_WINDOWS : { return _DEC_WS_59AEB4DD_Native_Win9x_driver; }
			case MX_IMAGE_SUBSYSTEM_WINDOWS_CE_GUI : { return _DEC_WS_DC6F79DC_Windows_CE; }
			case MX_IMAGE_SUBSYSTEM_EFI_APPLICATION : { return _DEC_WS_7A2156C0_EFI_application; }
			case MX_IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER : { return _DEC_WS_20821FAE_EFI_boot_service_driver; }
			case MX_IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER : { return _DEC_WS_EC50EFE4_EFI_runtime_driver; }
			case MX_IMAGE_SUBSYSTEM_EFI_ROM : { return _DEC_WS_B73B6DEE_EFI_ROM; }
			case MX_IMAGE_SUBSYSTEM_XBOX : { return _DEC_WS_D8156979_Xbox; }
			case MX_IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION : { return _DEC_WS_1CA00080_Windows_boot_application; }
			default : { return _DEC_WS_AF10C6E0_Unknown__ + CPeFormat::Dec( _ui16Subsystem ) + CSecureWString( 1, L')' ); }
		}
	}

	/**
	 * Gets the name of a data directory.
	 *
	 * \param _ui32Dir The data directory.
	 * \return Returns the name.
	 **/
	CSecureWString CPeFormat::DirectoryName( uint32_t _ui32Dir ) {
		switch ( _ui32Dir ) {
			case MX_IMAGE_DIRECTORY_ENTRY_EXPORT : { return _DEC_WS_2392616C_Export_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_IMPORT : { return _DEC_WS_F9394464_Import_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_RESOURCE : { return _DEC_WS_EA8232B8_Resource_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_EXCEPTION : { return _DEC_WS_E0F47EC6_Exception_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_SECURITY : { return _DEC_WS_0B59D20D_Certificate_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_BASERELOC : { return _DEC_WS_7D333C3E_Base_relocation_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_DEBUG : { return _DEC_WS_DBAFB553_Debug_directory; }
			case MX_IMAGE_DIRECTORY_ENTRY_ARCHITECTURE : { return _DEC_WS_3530C97C_Architecture_data; }
			case MX_IMAGE_DIRECTORY_ENTRY_GLOBALPTR : { return _DEC_WS_E19453AD_Global_pointer; }
			case MX_IMAGE_DIRECTORY_ENTRY_TLS : { return _DEC_WS_921F5D31_TLS_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG : { return _DEC_WS_8FE98C4C_Load_configuration_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT : { return _DEC_WS_9CA9F1A6_Bound_import_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_IAT : { return _DEC_WS_CF377C62_Import_address_table; }
			case MX_IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT : { return _DEC_WS_0D622035_Delay_import_descriptor; }
			case MX_IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR : { return _DEC_WS_13E84D03_CLR_runtime_header; }
			default : { return _DEC_WS_C0718F1B_Directory_ + CPeFormat::Dec( _ui32Dir ); }
		}
	}

}	// namespace mx
