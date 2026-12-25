#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace mx {

	/**
	 * Class CSymbolServer
	 * \brief Downloads files from symbol servers over HTTP or HTTPS and supplies the default symbol-cache folder.
	 **/
	class CSymbolServer {
	public :
		// == Functions.
		/**
		 * Downloads a file.  Only http and https URLs are accepted.
		 *
		 * \param _wsUrl The URL.
		 * \param _wsDest The file to create (replaced if it exists).
		 * \param _ui32TimeoutSec The timeout for each network operation, in seconds.
		 * \param _bCancel Set to true to abandon the download.
		 * \param _ui64MaxBytes The largest file accepted.
		 * \param _wsError Receives the reason on failure.
		 * \return Returns true if the file was downloaded completely.
		 **/
		static bool														Download( const std::wstring &_wsUrl, const std::wstring &_wsDest, uint32_t _ui32TimeoutSec, const std::atomic<bool> &_bCancel,
			uint64_t _ui64MaxBytes, std::wstring &_wsError );

		/**
		 * Gets the default symbol-cache folder.
		 *
		 * \return Returns the folder under the user's local application data.
		 **/
		static std::wstring												DefaultCacheDir();
	};

}	// namespace mx
