#pragma once

#include <string>

namespace mx {

	/**
	 * Converts decorated (mangled) C++ symbol names to readable declarations.
	 * Itanium-ABI names (GCC, Clang, MinGW) are decoded directly; Microsoft Visual C++ names are decoded through DbgHelp when it is available.
	 **/
	class CDemangler {
	public :
		// == Functions.
		/**
		 * Demangles a symbol of either supported scheme.
		 *
		 * \param _sName The decorated name.
		 * \param _sResult Receives the readable name.  Unchanged on failure.
		 * \return Returns true if the name was recognized and decoded.
		 **/
		static bool													Demangle( const std::string &_sName, std::string &_sResult );

		/**
		 * Demangles an Itanium-ABI symbol (beginning with _Z or __Z).
		 *
		 * \param _sName The decorated name.
		 * \param _sResult Receives the readable name.  Unchanged on failure.
		 * \return Returns true if the name was recognized and decoded.
		 **/
		static bool													DemangleItanium( const std::string &_sName, std::string &_sResult );

		/**
		 * Demangles a Microsoft Visual C++ symbol (beginning with ?) through DbgHelp.
		 *
		 * \param _sName The decorated name.
		 * \param _sResult Receives the readable name.  Unchanged on failure.
		 * \return Returns true if the name was recognized and decoded.
		 **/
		static bool													DemangleMsvc( const std::string &_sName, std::string &_sResult );

		/**
		 * Determines whether a name looks like a decorated C++ name.
		 *
		 * \param _sName The name to check.
		 * \return Returns true if the name uses a supported decoration scheme.
		 **/
		static bool													IsMangled( const std::string &_sName );

		/**
		 * Releases DbgHelp if it was loaded.
		 **/
		static void													ShutDown();
	};

}	// namespace mx
