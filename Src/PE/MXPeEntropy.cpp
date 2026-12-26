#include "MXPeEntropy.h"

#include "../Files/MXFile.h"
#include "../Utilities/MXUtilities.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mx {

	namespace {

		typedef CPeEntropy E;

		const int64_t * CLogTable() {
			static const std::vector<int64_t> s_vTable = []() {
				std::vector<int64_t> vRet( E::MAX_WINDOW + 2 );
				for ( size_t I = 2; I < vRet.size(); ++I ) { vRet[I] = int64_t( std::llround( double( I ) * std::log2( double( I ) ) * 4294967296.0 ) ); }
				return vRet;
			}();
			return s_vTable.data();
		}

		class CAccumulator {
		public :
			void Begin( uint64_t _ui64Start, uint32_t _ui32Window, uint32_t _ui32Stride, std::vector<E::MX_WINDOW> * _pvOut ) {
				m_ui64Start = _ui64Start;
				m_ui32Window = std::max<uint32_t>( _ui32Window, 1 );
				m_ui32Stride = std::max<uint32_t>( _ui32Stride, 1 );
				m_pvOut = _pvOut;
				m_vRing.assign( m_ui32Window, 0 );
				std::memset( m_ui32Counts, 0, sizeof( m_ui32Counts ) );
				m_hFull = E::MX_HISTOGRAM();
				m_i64Sum = 0;
				m_ui64N = 0;
				m_sIdx = 0;
				m_ui64NextEmit = m_ui32Window;
				m_ui64LastEnd = 0;
				m_dMin = 8.0;
				m_dMax = 0.0;
				m_dSum = 0.0;
				m_sCount = 0;
				m_bActive = true;
			}

			void Feed( const uint8_t * _pui8Data, size_t _sSize ) {
				if ( !m_bActive ) { return; }
				const int64_t * pi64F = CLogTable();
				const uint32_t ui32W = m_ui32Window;
				for ( size_t I = 0; I < _sSize; ++I ) {
					const uint8_t ui8B = _pui8Data[I];
					++m_hFull.ui64Counts[ui8B];
					if ( m_ui64N >= ui32W ) {
						const uint8_t ui8Out = m_vRing[m_sIdx];
						const uint32_t ui32C = m_ui32Counts[ui8Out];
						m_i64Sum += pi64F[ui32C-1] - pi64F[ui32C];
						m_ui32Counts[ui8Out] = ui32C - 1;
					}
					const uint32_t ui32C = m_ui32Counts[ui8B];
					m_i64Sum += pi64F[ui32C+1] - pi64F[ui32C];
					m_ui32Counts[ui8B] = ui32C + 1;
					m_vRing[m_sIdx] = ui8B;
					if ( ++m_sIdx == ui32W ) { m_sIdx = 0; }
					++m_ui64N;
					if ( m_ui64N == m_ui64NextEmit ) {
						Emit( m_ui64N - ui32W, ui32W );
						m_ui64NextEmit += m_ui32Stride;
					}
				}
				m_hFull.ui64Total += _sSize;
			}

			void End() {
				if ( !m_bActive ) { return; }
				m_bActive = false;
				if ( !m_ui64N ) { return; }
				if ( m_ui64N < m_ui32Window ) { Emit( 0, uint32_t( m_ui64N ) ); }
				else if ( m_ui64LastEnd < m_ui64N ) { Emit( m_ui64N - m_ui32Window, m_ui32Window ); }
			}

			const E::MX_HISTOGRAM & Full() const { return m_hFull; }
			double Min() const { return m_sCount ? m_dMin : 0.0; }
			double Max() const { return m_sCount ? m_dMax : 0.0; }
			double Mean() const { return m_sCount ? m_dSum / double( m_sCount ) : 0.0; }
			size_t Count() const { return m_sCount; }
			bool Active() const { return m_bActive; }

		protected :
			void Emit( uint64_t _ui64Rel, uint32_t _ui32Size ) {
				double dH = std::log2( double( _ui32Size ) ) - double( m_i64Sum ) / (double( _ui32Size ) * 4294967296.0);
				dH = std::clamp( dH, 0.0, 8.0 );
				if ( dH < 1e-9 ) { dH = 0.0; }
				m_dMin = std::min( m_dMin, dH );
				m_dMax = std::max( m_dMax, dH );
				m_dSum += dH;
				++m_sCount;
				m_ui64LastEnd = _ui64Rel + _ui32Size;
				if ( m_pvOut ) {
					E::MX_WINDOW wWin;
					wWin.ui64Offset = m_ui64Start + _ui64Rel;
					wWin.ui32Size = _ui32Size;
					wWin.fEntropy = float( dH );
					m_pvOut->push_back( wWin );
				}
			}

			uint64_t													m_ui64Start = 0;
			uint32_t													m_ui32Window = 1;
			uint32_t													m_ui32Stride = 1;
			std::vector<E::MX_WINDOW> *									m_pvOut = nullptr;
			std::vector<uint8_t>										m_vRing;
			uint32_t													m_ui32Counts[256] = {};
			E::MX_HISTOGRAM												m_hFull;
			int64_t														m_i64Sum = 0;
			uint64_t													m_ui64N = 0;
			size_t														m_sIdx = 0;
			uint64_t													m_ui64NextEmit = 0;
			uint64_t													m_ui64LastEnd = 0;
			double														m_dMin = 8.0;
			double														m_dMax = 0.0;
			double														m_dSum = 0.0;
			size_t														m_sCount = 0;
			bool														m_bActive = false;
		};

		std::wstring HexOff( uint64_t _ui64Value ) {
			std::wstring wsRet;
			const int iDigits = _ui64Value > 0xFFFFFFFFULL ? 16 : 8;
			for ( int I = iDigits - 1; I >= 0; --I ) {
				const uint32_t ui32D = uint32_t( (_ui64Value >> (I * 4)) & 0xF );
				wsRet.push_back( wchar_t( ui32D < 10 ? L'0' + ui32D : L'A' + ui32D - 10 ) );
			}
			return _DEC_WS_C041DD02_0x + wsRet;
		}

		std::wstring DecNum( uint64_t _ui64Value ) { return std::to_wstring( _ui64Value ); }

		std::wstring Fixed( double _dValue, int _iDecimals ) {
			if ( !std::isfinite( _dValue ) ) { _dValue = 0.0; }
			const bool bNeg = _dValue < 0.0;
			double dScale = 1.0;
			for ( int I = 0; I < _iDecimals; ++I ) { dScale *= 10.0; }
			const uint64_t ui64Scaled = uint64_t( std::llround( std::fabs( _dValue ) * dScale ) );
			const uint64_t ui64Div = uint64_t( dScale );
			std::wstring wsRet = std::to_wstring( ui64Scaled / ui64Div );
			if ( _iDecimals > 0 ) {
				std::wstring wsFrac = std::to_wstring( ui64Scaled % ui64Div );
				while ( wsFrac.size() < size_t( _iDecimals ) ) { wsFrac.insert( wsFrac.begin(), L'0' ); }
				wsRet.push_back( L'.' );
				wsRet += wsFrac;
			}
			return (bNeg && ui64Scaled) ? std::wstring( 1, L'-' ) + wsRet : wsRet;
		}

		std::wstring XmlEscape( const std::wstring &_wsText ) {
			std::wstring wsRet;
			for ( wchar_t wcC : _wsText ) {
				switch ( wcC ) {
					case L'&' : { wsRet += _DEC_WS_D502757E__amp_; break; }
					case L'<' : { wsRet += _DEC_WS_1F88486C__lt_; break; }
					case L'>' : { wsRet += _DEC_WS_13DDA78D__gt_; break; }
					case L'"' : { wsRet += _DEC_WS_41B70792__quot_; break; }
					default : { wsRet.push_back( wcC < 0x20 ? L' ' : wcC ); }
				}
			}
			return wsRet;
		}

		std::wstring JsonString( const std::wstring &_wsText ) {
			std::wstring wsRet( 1, L'"' );
			for ( wchar_t wcC : _wsText ) {
				if ( wcC == L'"' || wcC == L'\\' ) {
					wsRet.push_back( L'\\' );
					wsRet.push_back( wcC );
				}
				else if ( wcC < 0x20 ) {
					const wchar_t wcHex[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', L'A', L'B', L'C', L'D', L'E', L'F' };
					wsRet.push_back( L'\\' );
					wsRet.push_back( L'u' );
					wsRet.push_back( L'0' );
					wsRet.push_back( L'0' );
					wsRet.push_back( wcHex[(wcC >> 4) & 0xF] );
					wsRet.push_back( wcHex[wcC & 0xF] );
				}
				else { wsRet.push_back( wcC ); }
			}
			wsRet.push_back( L'"' );
			return wsRet;
		}

		std::wstring CsvField( const std::wstring &_wsText, wchar_t _wcSep ) {
			bool bQuote = false;
			for ( wchar_t wcC : _wsText ) { bQuote = bQuote || wcC == _wcSep || wcC == L'"' || wcC == L'\n' || wcC == L'\r'; }
			if ( _wcSep == L'\t' ) {
				std::wstring wsRet = _wsText;
				for ( auto & aC : wsRet ) {
					if ( aC == L'\t' || aC == L'\r' || aC == L'\n' ) { aC = L' '; }
				}
				return wsRet;
			}
			if ( !bQuote ) { return _wsText; }
			std::wstring wsRet( 1, L'"' );
			for ( wchar_t wcC : _wsText ) {
				if ( wcC == L'"' ) { wsRet.push_back( L'"' ); }
				wsRet.push_back( wcC );
			}
			wsRet.push_back( L'"' );
			return wsRet;
		}

		uint32_t Crc32( const uint8_t * _pui8Data, size_t _sSize, uint32_t _ui32Crc ) {
			static const std::vector<uint32_t> s_vTable = []() {
				std::vector<uint32_t> vRet( 256 );
				for ( uint32_t I = 0; I < 256; ++I ) {
					uint32_t ui32C = I;
					for ( int K = 0; K < 8; ++K ) { ui32C = (ui32C & 1) ? (0xEDB88320U ^ (ui32C >> 1)) : (ui32C >> 1); }
					vRet[I] = ui32C;
				}
				return vRet;
			}();
			uint32_t ui32C = ~_ui32Crc;
			for ( size_t I = 0; I < _sSize; ++I ) { ui32C = s_vTable[(ui32C ^ _pui8Data[I]) & 0xFF] ^ (ui32C >> 8); }
			return ~ui32C;
		}

		class CBitWriter {
		public :
			void Bits( uint32_t _ui32Value, uint32_t _ui32Count ) {
				m_ui64Acc |= uint64_t( _ui32Value ) << m_ui32Bits;
				m_ui32Bits += _ui32Count;
				while ( m_ui32Bits >= 8 ) {
					m_vOut.push_back( uint8_t( m_ui64Acc ) );
					m_ui64Acc >>= 8;
					m_ui32Bits -= 8;
				}
			}

			void Huffman( uint32_t _ui32Code, uint32_t _ui32Len ) {
				uint32_t ui32Rev = 0;
				for ( uint32_t I = 0; I < _ui32Len; ++I ) { ui32Rev |= ((_ui32Code >> I) & 1) << (_ui32Len - 1 - I); }
				Bits( ui32Rev, _ui32Len );
			}

			void Flush() {
				if ( m_ui32Bits ) { m_vOut.push_back( uint8_t( m_ui64Acc ) ); }
				m_ui64Acc = 0;
				m_ui32Bits = 0;
			}

			std::vector<uint8_t>										m_vOut;
			uint64_t													m_ui64Acc = 0;
			uint32_t													m_ui32Bits = 0;
		};

		void FixedLiteral( CBitWriter &_bwOut, uint32_t _ui32Sym ) {
			if ( _ui32Sym < 144 ) { _bwOut.Huffman( 0x30 + _ui32Sym, 8 ); }
			else if ( _ui32Sym < 256 ) { _bwOut.Huffman( 0x190 + (_ui32Sym - 144), 9 ); }
			else if ( _ui32Sym < 280 ) { _bwOut.Huffman( _ui32Sym - 256, 7 ); }
			else { _bwOut.Huffman( 0xC0 + (_ui32Sym - 280), 8 ); }
		}

		void WriteMatch( CBitWriter &_bwOut, uint32_t _ui32Len, uint32_t _ui32Dist ) {
			static const uint16_t s_ui16LenBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
			static const uint8_t s_ui8LenExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
			static const uint16_t s_ui16DistBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
			static const uint8_t s_ui8DistExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
			uint32_t ui32L = 28;
			while ( ui32L > 0 && s_ui16LenBase[ui32L] > _ui32Len ) { --ui32L; }
			FixedLiteral( _bwOut, 257 + ui32L );
			if ( s_ui8LenExtra[ui32L] ) { _bwOut.Bits( _ui32Len - s_ui16LenBase[ui32L], s_ui8LenExtra[ui32L] ); }
			uint32_t ui32D = 29;
			while ( ui32D > 0 && s_ui16DistBase[ui32D] > _ui32Dist ) { --ui32D; }
			_bwOut.Huffman( ui32D, 5 );
			if ( s_ui8DistExtra[ui32D] ) { _bwOut.Bits( _ui32Dist - s_ui16DistBase[ui32D], s_ui8DistExtra[ui32D] ); }
		}

		void PngChunk( std::vector<uint8_t> &_vOut, const char * _pcType, const std::vector<uint8_t> &_vData ) {
			const uint32_t ui32Len = uint32_t( _vData.size() );
			_vOut.push_back( uint8_t( ui32Len >> 24 ) );
			_vOut.push_back( uint8_t( ui32Len >> 16 ) );
			_vOut.push_back( uint8_t( ui32Len >> 8 ) );
			_vOut.push_back( uint8_t( ui32Len ) );
			const size_t sTypeAt = _vOut.size();
			for ( int I = 0; I < 4; ++I ) { _vOut.push_back( uint8_t( _pcType[I] ) ); }
			_vOut.insert( _vOut.end(), _vData.begin(), _vData.end() );
			const uint32_t ui32Crc = Crc32( _vOut.data() + sTypeAt, _vData.size() + 4, 0 );
			_vOut.push_back( uint8_t( ui32Crc >> 24 ) );
			_vOut.push_back( uint8_t( ui32Crc >> 16 ) );
			_vOut.push_back( uint8_t( ui32Crc >> 8 ) );
			_vOut.push_back( uint8_t( ui32Crc ) );
		}

	}	// namespace

	// == MX_HISTOGRAM.
	/**
	 * Gets the Shannon entropy.
	 *
	 * \return Returns the entropy in bits per byte.
	 **/
	double CPeEntropy::MX_HISTOGRAM::Entropy() const { return CPeEntropy::Entropy( ui64Counts, ui64Total ); }

	/**
	 * Counts the distinct byte values.
	 *
	 * \return Returns 0 to 256.
	 **/
	uint32_t CPeEntropy::MX_HISTOGRAM::Distinct() const {
		uint32_t ui32Ret = 0;
		for ( auto aC : ui64Counts ) { ui32Ret += aC ? 1 : 0; }
		return ui32Ret;
	}

	/**
	 * Adds bytes.
	 *
	 * \param _pui8Data The bytes.
	 * \param _sSize The number of bytes.
	 **/
	void CPeEntropy::MX_HISTOGRAM::Add( const uint8_t * _pui8Data, size_t _sSize ) {
		for ( size_t I = 0; I < _sSize; ++I ) { ++ui64Counts[_pui8Data[I]]; }
		ui64Total += _sSize;
	}

	/**
	 * Adds another histogram.
	 *
	 * \param _hOther The histogram.
	 **/
	void CPeEntropy::MX_HISTOGRAM::Add( const MX_HISTOGRAM &_hOther ) {
		for ( size_t I = 0; I < 256; ++I ) { ui64Counts[I] += _hOther.ui64Counts[I]; }
		ui64Total += _hOther.ui64Total;
	}

	// == Functions.
	/**
	 * Divides a PE file into physical regions: headers, sections, unassigned gaps, trailing data, and certificates.
	 *
	 * \param _poPe The PE file.
	 * \return Returns the regions in file order; together they cover the file exactly once.
	 **/
	std::vector<CPeEntropy::MX_REGION> CPeEntropy::BuildRegions( const CPeObject &_poPe ) {
		std::vector<MX_REGION> vRet;
		const uint64_t ui64File = _poPe.FileSize();
		if ( !ui64File ) { return vRet; }
		const uint64_t ui64Headers = std::min<uint64_t>( _poPe.SizeOfHeaders() ? _poPe.SizeOfHeaders() : ui64File, ui64File );
		struct MX_SECT {
			size_t														sIdx;
			uint64_t													ui64Start;
			uint64_t													ui64End;
		};
		std::vector<MX_SECT> vSects;
		const auto & vSections = _poPe.Sections();
		uint64_t ui64LastEnd = ui64Headers;
		for ( size_t I = 0; I < vSections.size(); ++I ) {
			const uint64_t ui64Start = vSections[I].PointerToRawData;
			if ( !vSections[I].SizeOfRawData || ui64Start >= ui64File ) { continue; }
			const uint64_t ui64End = std::min<uint64_t>( ui64Start + vSections[I].SizeOfRawData, ui64File );
			vSects.push_back( { I, ui64Start, ui64End } );
			ui64LastEnd = std::max( ui64LastEnd, ui64End );
		}
		uint64_t ui64CertStart = 0, ui64CertEnd = 0;
		if ( _poPe.DataDirectory().size() > MX_IMAGE_DIRECTORY_ENTRY_SECURITY ) {
			const auto & ddCert = _poPe.DataDirectory()[MX_IMAGE_DIRECTORY_ENTRY_SECURITY];
			if ( ddCert.VirtualAddress && ddCert.Size && ddCert.VirtualAddress < ui64File ) {
				ui64CertStart = ddCert.VirtualAddress;
				ui64CertEnd = std::min<uint64_t>( uint64_t( ddCert.VirtualAddress ) + ddCert.Size, ui64File );
			}
		}
		std::vector<uint64_t> vCuts = { 0, ui64File, ui64Headers, ui64LastEnd };
		if ( ui64CertEnd > ui64CertStart ) {
			vCuts.push_back( ui64CertStart );
			vCuts.push_back( ui64CertEnd );
		}
		for ( auto & aS : vSects ) {
			vCuts.push_back( aS.ui64Start );
			vCuts.push_back( aS.ui64End );
		}
		std::sort( vCuts.begin(), vCuts.end() );
		vCuts.erase( std::unique( vCuts.begin(), vCuts.end() ), vCuts.end() );
		auto fSectionName = [&]( size_t _sIdx ) -> std::wstring {
			std::wstring wsName;
			for ( size_t I = 0; I < MX_IMAGE_SIZEOF_SHORT_NAME && vSections[_sIdx].Name[I]; ++I ) {
				const uint8_t ui8C = vSections[_sIdx].Name[I];
				wsName.push_back( (ui8C >= 0x20 && ui8C < 0x7F) ? wchar_t( ui8C ) : wchar_t( 0xFFFD ) );
			}
			return wsName.empty() ? (_DEC_WS_20822180_Section_ + std::to_wstring( _sIdx + 1 )) : wsName;
		};
		for ( size_t I = 0; I + 1 < vCuts.size(); ++I ) {
			const uint64_t ui64A = vCuts[I], ui64B = vCuts[I+1];
			if ( ui64A >= ui64B || ui64A >= ui64File ) { continue; }
			uint8_t ui8Kind = MX_RK_GAP;
			size_t sSection = SIZE_MAX;
			if ( ui64CertEnd > ui64CertStart && ui64A >= ui64CertStart && ui64A < ui64CertEnd ) { ui8Kind = MX_RK_CERTIFICATES; }
			else if ( ui64A < ui64Headers ) { ui8Kind = MX_RK_HEADERS; }
			else {
				for ( auto & aS : vSects ) {
					if ( ui64A >= aS.ui64Start && ui64A < aS.ui64End ) {
						ui8Kind = MX_RK_SECTION;
						sSection = aS.sIdx;
						break;
					}
				}
				if ( ui8Kind == MX_RK_GAP && ui64A >= ui64LastEnd ) { ui8Kind = MX_RK_TRAILING; }
			}
			if ( vRet.size() && vRet.back().ui8Kind == ui8Kind && vRet.back().sSection == sSection && vRet.back().ui64Offset + vRet.back().ui64Size == ui64A ) {
				vRet.back().ui64Size += ui64B - ui64A;
				continue;
			}
			MX_REGION rReg;
			rReg.ui8Kind = ui8Kind;
			rReg.sSection = sSection;
			rReg.ui64Offset = ui64A;
			rReg.ui64Size = ui64B - ui64A;
			switch ( ui8Kind ) {
				case MX_RK_HEADERS : {
					rReg.wsName = _DEC_WS_38BE7619_Headers;
					rReg.bMapped = true;
					rReg.ui32Rva = uint32_t( ui64A );
					break;
				}
				case MX_RK_SECTION : {
					rReg.wsName = fSectionName( sSection );
					rReg.ui32Characteristics = vSections[sSection].Characteristics;
					const uint64_t ui64Delta = ui64A - vSections[sSection].PointerToRawData;
					rReg.ui32Rva = uint32_t( vSections[sSection].VirtualAddress + ui64Delta );
					rReg.bMapped = true;
					break;
				}
				case MX_RK_CERTIFICATES : { rReg.wsName = _DEC_WS_951720A7_Certificates; break; }
				case MX_RK_TRAILING : { rReg.wsName = _DEC_WS_4463A04D_Trailing_data; break; }
				default : { rReg.wsName = _DEC_WS_46AE6CBF_Unassigned; }
			}
			vRet.push_back( rReg );
		}
		for ( auto & aReg : vRet ) {
			if ( aReg.ui8Kind == MX_RK_HEADERS ) { aReg.ui32MappedSize = uint32_t( std::min<uint64_t>( aReg.ui64Size, 0xFFFFFFFFULL ) ); }
			else if ( aReg.ui8Kind == MX_RK_SECTION ) {
				const auto & sSect = vSections[aReg.sSection];
				const uint64_t ui64Limit = sSect.Misc.VirtualSize ? sSect.Misc.VirtualSize : sSect.SizeOfRawData;
				const uint64_t ui64Delta = aReg.ui64Offset - sSect.PointerToRawData;
				aReg.ui32MappedSize = ui64Delta < ui64Limit ? uint32_t( std::min<uint64_t>( aReg.ui64Size, ui64Limit - ui64Delta ) ) : 0;
				aReg.bMapped = aReg.ui32MappedSize != 0;
			}
		}
		return vRet;
	}

	/**
	 * Gets the number of bytes Analyze() reads.
	 *
	 * \param _ui64FileSize The size of the file.
	 * \param _pParams The parameters.
	 * \return Returns the number of bytes.
	 **/
	uint64_t CPeEntropy::WorkSize( uint64_t _ui64FileSize, const MX_PARAMS &_pParams ) {
		return _pParams.bRegions ? _ui64FileSize : _pParams.ui64Size;
	}

	/**
	 * Analyzes a file.
	 *
	 * \param _wsPath The file.
	 * \param _ui64FileSize The size of the file.
	 * \param _vRegions The regions (from BuildRegions()).
	 * \param _pParams The parameters.
	 * \param _rResult Receives the result.
	 * \param _abCancel Set by another thread to stop.
	 * \param _aui64Progress Receives the number of bytes processed.
	 * \return Returns true if the analysis finished.
	 **/
	bool CPeEntropy::Analyze( const std::wstring &_wsPath, uint64_t _ui64FileSize, const std::vector<MX_REGION> &_vRegions, const MX_PARAMS &_pParams,
		MX_RESULT &_rResult, const std::atomic<bool> &_abCancel, std::atomic<uint64_t> &_aui64Progress ) {
		_rResult = MX_RESULT();
		_rResult.pParams = _pParams;
		const uint32_t ui32W = _pParams.ui32Window;
		if ( ui32W < 16 || ui32W > MAX_WINDOW || (ui32W & (ui32W - 1)) ) {
			_rResult.wsError = _DEC_WS_F48E27BB_The_window_size_is_not_supported_;
			return false;
		}
		if ( !_pParams.ui64Size || _pParams.ui64Start >= _ui64FileSize || _pParams.ui64Size > _ui64FileSize - _pParams.ui64Start ) {
			_rResult.wsError = _DEC_WS_A34135C6_The_analysis_range_is_outside_the_file_;
			return false;
		}
		const uint32_t ui32Div = (_pParams.ui32StrideDiv == 1 || _pParams.ui32StrideDiv == 4) ? _pParams.ui32StrideDiv : 2;
		const uint32_t ui32BaseStride = ui32W / ui32Div;
		uint64_t ui64Stride = ui32BaseStride;
		while ( (_pParams.ui64Size / ui64Stride) + 2 > MAX_WINDOWS ) {
			ui64Stride *= 2;
			_rResult.bStrideRaised = true;
		}
		if ( ui64Stride > 0x80000000ULL ) {
			_rResult.wsError = _DEC_WS_CDDB1E61_The_analysis_range_is_too_large_;
			return false;
		}
		_rResult.ui32Stride = uint32_t( ui64Stride );
		CFile fFile;
		if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) {
			_rResult.wsError = _DEC_WS_8A93A0B1_The_file_could_not_be_opened_;
			return false;
		}
		const uint64_t ui64ScopeStart = _pParams.ui64Start;
		const uint64_t ui64ScopeEnd = _pParams.ui64Start + _pParams.ui64Size;
		const uint64_t ui64ReadStart = _pParams.bRegions ? 0 : ui64ScopeStart;
		const uint64_t ui64ReadEnd = _pParams.bRegions ? _ui64FileSize : ui64ScopeEnd;
		try {
			_rResult.vWindows.reserve( size_t( std::min<uint64_t>( _pParams.ui64Size / ui64Stride + 2, MAX_WINDOWS ) ) );
			std::vector<MX_REGION> vRegions;
			if ( _pParams.bRegions ) { vRegions = _vRegions; }
			CAccumulator aScope, aRegion;
			size_t sRegion = 0;
			if ( _pParams.bRegions && vRegions.size() ) { aRegion.Begin( vRegions[0].ui64Offset, ui32W, ui32BaseStride, nullptr ); }
			std::vector<uint8_t> vBuffer( 1024 * 1024 );
			if ( fFile.MovePointerTo( ui64ReadStart ) != ui64ReadStart ) {
				_rResult.wsError = _DEC_WS_56C7200E_The_file_could_not_be_read_;
				return false;
			}
			bool bScopeStarted = false;
			uint64_t ui64Pos = ui64ReadStart;
			while ( ui64Pos < ui64ReadEnd ) {
				if ( _abCancel ) {
					_rResult.wsError = _DEC_WS_4470437A_Cancelled_;
					return false;
				}
				const DWORD dwWant = DWORD( std::min<uint64_t>( vBuffer.size(), ui64ReadEnd - ui64Pos ) );
				const DWORD dwGot = fFile.Read( vBuffer.data(), dwWant );
				if ( dwGot != dwWant ) {
					_rResult.wsError = _DEC_WS_56C7200E_The_file_could_not_be_read_;
					return false;
				}
				const uint64_t ui64ChunkEnd = ui64Pos + dwGot;
				if ( ui64ScopeStart < ui64ChunkEnd && ui64ScopeEnd > ui64Pos ) {
					if ( !bScopeStarted ) {
						aScope.Begin( ui64ScopeStart, ui32W, uint32_t( ui64Stride ), &_rResult.vWindows );
						bScopeStarted = true;
					}
					const uint64_t ui64A = std::max( ui64ScopeStart, ui64Pos );
					const uint64_t ui64B = std::min( ui64ScopeEnd, ui64ChunkEnd );
					aScope.Feed( vBuffer.data() + (ui64A - ui64Pos), size_t( ui64B - ui64A ) );
				}
				if ( _pParams.bRegions ) {
					uint64_t ui64P = ui64Pos;
					while ( ui64P < ui64ChunkEnd && sRegion < vRegions.size() ) {
						MX_REGION & rReg = vRegions[sRegion];
						const uint64_t ui64RegEnd = rReg.ui64Offset + rReg.ui64Size;
						const uint64_t ui64B = std::min( ui64RegEnd, ui64ChunkEnd );
						if ( ui64B > ui64P && ui64P >= rReg.ui64Offset ) { aRegion.Feed( vBuffer.data() + (ui64P - ui64Pos), size_t( ui64B - ui64P ) ); }
						ui64P = std::max( ui64P, ui64B );
						if ( ui64P >= ui64RegEnd ) {
							aRegion.End();
							rReg.hHistogram = aRegion.Full();
							rReg.dEntropy = rReg.hHistogram.Entropy();
							rReg.dMin = aRegion.Min();
							rReg.dMax = aRegion.Max();
							rReg.dMean = aRegion.Mean();
							rReg.sWindows = aRegion.Count();
							rReg.bStats = true;
							_rResult.hFile.Add( rReg.hHistogram );
							++sRegion;
							if ( sRegion < vRegions.size() ) { aRegion.Begin( vRegions[sRegion].ui64Offset, ui32W, ui32BaseStride, nullptr ); }
						}
					}
				}
				ui64Pos = ui64ChunkEnd;
				_aui64Progress += dwGot;
			}
			aScope.End();
			_rResult.hScope = aScope.Full();
			_rResult.dScope = _rResult.hScope.Entropy();
			_rResult.dMin = aScope.Min();
			_rResult.dMax = aScope.Max();
			if ( _pParams.bRegions ) {
				_rResult.vRegions = std::move( vRegions );
				_rResult.bRegions = true;
				_rResult.dFile = _rResult.hFile.Entropy();
			}
		}
		catch ( ... ) {
			_rResult.wsError = _DEC_WS_A9A38EDE_There_is_not_enough_memory_for_the_analysis_;
			_rResult.vWindows.clear();
			return false;
		}
		_rResult.bOk = true;
		return true;
	}

	/**
	 * Reads bytes from a file.
	 *
	 * \param _wsPath The file.
	 * \param _ui64Offset The file offset.
	 * \param _sSize The number of bytes.
	 * \param _vData Receives the bytes.
	 * \return Returns true if every byte was read.
	 **/
	bool CPeEntropy::ReadBytes( const std::wstring &_wsPath, uint64_t _ui64Offset, size_t _sSize, std::vector<uint8_t> &_vData ) {
		_vData.clear();
		if ( !_sSize || _sSize > 0x7FFFFFFF ) { return false; }
		CFile fFile;
		if ( !fFile.OpenFile( _wsPath.c_str(), TRUE ) ) { return false; }
		if ( fFile.MovePointerTo( _ui64Offset ) != _ui64Offset ) { return false; }
		try {
			_vData.resize( _sSize );
		}
		catch ( ... ) { return false; }
		const DWORD dwGot = fFile.Read( _vData.data(), DWORD( _sSize ) );
		_vData.resize( dwGot );
		return dwGot == DWORD( _sSize );
	}

	/**
	 * Calculates the Shannon entropy of counts.
	 *
	 * \param _pui64Counts 256 counts.
	 * \param _ui64Total Their sum.
	 * \return Returns the entropy in bits per byte.
	 **/
	double CPeEntropy::Entropy( const uint64_t * _pui64Counts, uint64_t _ui64Total ) {
		if ( !_ui64Total ) { return 0.0; }
		double dRet = 0.0;
		const double dTotal = double( _ui64Total );
		for ( size_t I = 0; I < 256; ++I ) {
			if ( !_pui64Counts[I] ) { continue; }
			const double dP = double( _pui64Counts[I] ) / dTotal;
			dRet -= dP * std::log2( dP );
		}
		return std::clamp( dRet, 0.0, 8.0 );
	}

	/**
	 * Classifies an entropy.
	 *
	 * \param _dEntropy The entropy.
	 * \param _dLow The low threshold (inclusive).
	 * \param _dHigh The high threshold (inclusive).
	 * \return Returns the class (MX_CLASS).
	 **/
	uint8_t CPeEntropy::Classify( double _dEntropy, double _dLow, double _dHigh ) {
		if ( _dEntropy >= _dHigh ) { return MX_C_HIGH; }
		if ( _dEntropy <= _dLow ) { return MX_C_LOW; }
		return MX_C_MIDDLE;
	}

	/**
	 * Combines consecutive windows of the low or high class.
	 *
	 * \param _vWindows The windows.
	 * \param _dLow The low threshold.
	 * \param _dHigh The high threshold.
	 * \param _vRegions The regions, to name the region of each run.
	 * \return Returns the runs in file order.
	 **/
	std::vector<CPeEntropy::MX_RUN> CPeEntropy::Runs( const std::vector<MX_WINDOW> &_vWindows, double _dLow, double _dHigh, const std::vector<MX_REGION> &_vRegions ) {
		std::vector<MX_RUN> vRet;
		MX_RUN rCur;
		bool bOpen = false;
		double dSum = 0.0;
		auto fClose = [&]() {
			if ( !bOpen ) { return; }
			rCur.dMean = dSum / double( rCur.sCount );
			rCur.sRegion = RegionAt( _vRegions, rCur.ui64Start, rCur.ui64End - rCur.ui64Start );
			vRet.push_back( rCur );
			bOpen = false;
		};
		for ( size_t I = 0; I < _vWindows.size(); ++I ) {
			const MX_WINDOW & wWin = _vWindows[I];
			const uint8_t ui8Class = Classify( wWin.fEntropy, _dLow, _dHigh );
			if ( ui8Class == MX_C_MIDDLE ) {
				fClose();
				continue;
			}
			if ( bOpen && rCur.ui8Class == ui8Class && wWin.ui64Offset <= rCur.ui64End ) {
				rCur.ui64End = std::max( rCur.ui64End, wWin.ui64Offset + wWin.ui32Size );
				++rCur.sCount;
				dSum += wWin.fEntropy;
				continue;
			}
			fClose();
			rCur = MX_RUN();
			rCur.ui8Class = ui8Class;
			rCur.ui64Start = wWin.ui64Offset;
			rCur.ui64End = wWin.ui64Offset + wWin.ui32Size;
			rCur.sFirst = I;
			rCur.sCount = 1;
			dSum = wWin.fEntropy;
			bOpen = true;
		}
		fClose();
		return vRet;
	}

	/**
	 * Finds the region that contains a range.
	 *
	 * \param _vRegions The regions.
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The size.
	 * \return Returns the region, or SIZE_MAX if the range spans several regions or none.
	 **/
	size_t CPeEntropy::RegionAt( const std::vector<MX_REGION> &_vRegions, uint64_t _ui64Offset, uint64_t _ui64Size ) {
		auto aIt = std::upper_bound( _vRegions.begin(), _vRegions.end(), _ui64Offset, []( uint64_t _ui64V, const MX_REGION &_rReg ) { return _ui64V < _rReg.ui64Offset; } );
		if ( aIt == _vRegions.begin() ) { return SIZE_MAX; }
		--aIt;
		const uint64_t ui64End = aIt->ui64Offset + aIt->ui64Size;
		if ( _ui64Offset >= ui64End ) { return SIZE_MAX; }
		if ( _ui64Size > ui64End - _ui64Offset ) { return SIZE_MAX; }
		return size_t( aIt - _vRegions.begin() );
	}

	/**
	 * Finds the window nearest to a file offset.
	 *
	 * \param _vWindows The windows.
	 * \param _ui64Offset The file offset.
	 * \return Returns the window, or SIZE_MAX if there are none.
	 **/
	size_t CPeEntropy::NearestWindow( const std::vector<MX_WINDOW> &_vWindows, uint64_t _ui64Offset ) {
		if ( _vWindows.empty() ) { return SIZE_MAX; }
		auto fCenter = [&]( size_t _sIdx ) { return _vWindows[_sIdx].ui64Offset + _vWindows[_sIdx].ui32Size / 2; };
		size_t sLo = 0, sHi = _vWindows.size();
		while ( sLo < sHi ) {
			const size_t sMid = sLo + (sHi - sLo) / 2;
			if ( fCenter( sMid ) < _ui64Offset ) { sLo = sMid + 1; }
			else { sHi = sMid; }
		}
		if ( sLo >= _vWindows.size() ) { return _vWindows.size() - 1; }
		if ( sLo == 0 ) { return 0; }
		const uint64_t ui64A = _ui64Offset - fCenter( sLo - 1 );
		const uint64_t ui64B = fCenter( sLo ) - _ui64Offset;
		return ui64A <= ui64B ? sLo - 1 : sLo;
	}

	/**
	 * Converts a file range to an RVA.
	 *
	 * \param _vRegions The regions.
	 * \param _ui64Offset The file offset.
	 * \param _ui64Size The size.
	 * \param _ui32Rva Receives the RVA.
	 * \return Returns true if the whole range lies in one mapped region.
	 **/
	bool CPeEntropy::OffsetToRva( const std::vector<MX_REGION> &_vRegions, uint64_t _ui64Offset, uint64_t _ui64Size, uint32_t &_ui32Rva ) {
		const size_t sReg = RegionAt( _vRegions, _ui64Offset, std::max<uint64_t>( _ui64Size, 1 ) );
		if ( sReg == SIZE_MAX || !_vRegions[sReg].bMapped ) { return false; }
		const uint64_t ui64Delta = _ui64Offset - _vRegions[sReg].ui64Offset;
		if ( ui64Delta >= _vRegions[sReg].ui32MappedSize ) { return false; }
		_ui32Rva = uint32_t( _vRegions[sReg].ui32Rva + ui64Delta );
		return true;
	}

	/**
	 * Gets the access text of section characteristics (for example "R-X").
	 *
	 * \param _ui32Characteristics The characteristics.
	 * \return Returns the text.
	 **/
	std::wstring CPeEntropy::AccessText( uint32_t _ui32Characteristics ) {
		std::wstring wsRet( 3, L'-' );
		if ( _ui32Characteristics & 0x40000000 ) { wsRet[0] = L'R'; }
		if ( _ui32Characteristics & 0x80000000 ) { wsRet[1] = L'W'; }
		if ( _ui32Characteristics & 0x20000000 ) { wsRet[2] = L'X'; }
		return wsRet;
	}

	/**
	 * Gets the name of a class.
	 *
	 * \param _ui8Class The class (MX_CLASS).
	 * \return Returns the name.
	 **/
	std::wstring CPeEntropy::ClassName( uint8_t _ui8Class ) {
		switch ( _ui8Class ) {
			case MX_C_LOW : { return _DEC_WS_AAC53E41_Low; }
			case MX_C_HIGH : { return _DEC_WS_51374B6B_High; }
			default : { return _DEC_WS_992C1FF9_Middle; }
		}
	}

	/**
	 * Formats an entropy with 3 decimals.
	 *
	 * \param _dEntropy The entropy.
	 * \return Returns the text.
	 **/
	std::wstring CPeEntropy::EntropyText( double _dEntropy ) { return Fixed( _dEntropy, 3 ); }

	/**
	 * Builds a text export (CSV, TSV, JSON, or plain text).
	 *
	 * \param _eExport The options.
	 * \param _esSource The data.
	 * \return Returns the text.
	 **/
	std::wstring CPeEntropy::ExportText( const MX_EXPORT &_eExport, const MX_EXPORT_SOURCE &_esSource ) {
		std::wstring wsOut;
		if ( !_esSource.prResult ) { return wsOut; }
		const MX_RESULT & rRes = (*_esSource.prResult);
		static const std::vector<MX_REGION> s_vNone;
		const std::vector<MX_REGION> & vRegions = _esSource.pvRegions ? (*_esSource.pvRegions) : s_vNone;
		const uint64_t ui64R0 = _esSource.ui64RangeStart, ui64R1 = _esSource.ui64RangeEnd;
		auto fIn = [&]( uint64_t _ui64A, uint64_t _ui64B ) { return _ui64A < ui64R1 && _ui64B > ui64R0; };
		const std::wstring wsNl = std::wstring( { L'\r', L'\n' } );
		const uint32_t ui32F = _eExport.ui32Format;
		const bool bSep = ui32F == MX_EF_CSV || ui32F == MX_EF_TSV;
		const wchar_t wcSep = ui32F == MX_EF_TSV ? L'\t' : L',';

		struct MX_TABLE {
			std::wstring												wsTitle;
			std::wstring												wsKey;
			std::vector<std::wstring>									vColumns;
			std::vector<std::wstring>									vKeys;
			std::vector<bool>											vNumeric;
			std::vector<std::vector<std::wstring>>						vRows;
		};
		std::vector<MX_TABLE> vTables;
		std::vector<std::pair<std::wstring, std::wstring>> vSummary, vParams;
		auto fClassFilter = [&]( uint8_t _ui8Class ) { return (_ui8Class == MX_C_HIGH && (_eExport.ui32Include & MX_EI_HIGH)) || (_ui8Class == MX_C_LOW && (_eExport.ui32Include & MX_EI_LOW)); };

		if ( _eExport.ui32Include & MX_EI_SUMMARY ) {
			vSummary = {
				{ _DEC_WS_2CAD992E_File, _esSource.wsFile },
				{ _DEC_WS_874FB9B9_File_size, DecNum( _esSource.ui64FileSize ) },
				{ _DEC_WS_C8322182_File_entropy, Fixed( rRes.bRegions ? rRes.dFile : 0.0, 6 ) },
				{ _DEC_WS_18F8AEB9_Scope_start, HexOff( rRes.pParams.ui64Start ) },
				{ _DEC_WS_7E98C0FB_Scope_size, DecNum( rRes.pParams.ui64Size ) },
				{ _DEC_WS_5D66FD1D_Scope_entropy, Fixed( rRes.dScope, 6 ) },
				{ _DEC_WS_2C5ABC07_Windows, DecNum( rRes.vWindows.size() ) },
				{ _DEC_WS_F2DFCB00_Window_minimum, Fixed( rRes.dMin, 6 ) },
				{ _DEC_WS_F12C2B4F_Window_maximum, Fixed( rRes.dMax, 6 ) },
			};
		}
		if ( _eExport.ui32Include & MX_EI_PARAMETERS ) {
			vParams = {
				{ _DEC_WS_AB6C7781_Window_size, DecNum( rRes.pParams.ui32Window ) },
				{ _DEC_WS_8DF33E39_Stride, DecNum( rRes.ui32Stride ) },
				{ _DEC_WS_C7880123_Stride_enlarged, rRes.bStrideRaised ? _DEC_WS_75E735A9_yes : _DEC_WS_67AA281F_no },
				{ _DEC_WS_E7B2E733_Low_threshold, Fixed( _esSource.dLow, 3 ) },
				{ _DEC_WS_DECE8FA4_High_threshold, Fixed( _esSource.dHigh, 3 ) },
				{ _DEC_WS_5246754D_Range, _esSource.wsRangeName },
				{ _DEC_WS_BC868D35_Range_start, HexOff( ui64R0 ) },
				{ _DEC_WS_66C96881_Range_end, HexOff( ui64R1 ) },
			};
		}
		if ( _eExport.ui32Include & MX_EI_WINDOWS ) {
			MX_TABLE tTable;
			tTable.wsTitle = _DEC_WS_2C5ABC07_Windows;
			tTable.wsKey = _DEC_WS_E3E7859B_windows;
			tTable.vColumns = { _DEC_WS_41B24805_Index, _DEC_WS_5EA6CFE6_Offset, _DEC_WS_57F28B54_Size, _DEC_WS_31A8F9E1_Entropy, _DEC_WS_2C8A369B_Class };
			tTable.vKeys = { _DEC_WS_80736701_index, _DEC_WS_590ACAD0_offset, _DEC_WS_F7C0246A_size, _DEC_WS_FE15C07D_entropy, _DEC_WS_ED4B199F_class };
			tTable.vNumeric = { true, false, true, true, false };
			for ( size_t I = 0; I < rRes.vWindows.size(); ++I ) {
				const MX_WINDOW & wWin = rRes.vWindows[I];
				if ( !fIn( wWin.ui64Offset, wWin.ui64Offset + wWin.ui32Size ) ) { continue; }
				tTable.vRows.push_back( { DecNum( I ), HexOff( wWin.ui64Offset ), DecNum( wWin.ui32Size ), Fixed( wWin.fEntropy, 4 ), ClassName( Classify( wWin.fEntropy, _esSource.dLow, _esSource.dHigh ) ) } );
			}
			vTables.push_back( std::move( tTable ) );
		}
		if ( _eExport.ui32Include & MX_EI_REGIONS ) {
			MX_TABLE tTable;
			tTable.wsTitle = _DEC_WS_6DDA406F_Regions;
			tTable.wsKey = _DEC_WS_A26779F3_regions;
			tTable.vColumns = { _DEC_WS_08CEF440_Region, _DEC_WS_5EA6CFE6_Offset, _DEC_WS_57F28B54_Size, _DEC_WS_31A8F9E1_Entropy, _DEC_WS_99365B30_Min, _DEC_WS_D0CA408E_Mean, _DEC_WS_A53B6469_Max, _DEC_WS_2C5ABC07_Windows, _DEC_WS_2CECF817_Type };
			tTable.vKeys = { _DEC_WS_0F62F176_region, _DEC_WS_590ACAD0_offset, _DEC_WS_F7C0246A_size, _DEC_WS_FE15C07D_entropy, _DEC_WS_A17B1DD0_min, _DEC_WS_70F8EFB0_mean, _DEC_WS_9D762289_max, _DEC_WS_E3E7859B_windows, _DEC_WS_8CDE5729_type };
			tTable.vNumeric = { false, false, true, true, true, true, true, true, false };
			for ( const auto & aReg : vRegions ) {
				if ( !fIn( aReg.ui64Offset, aReg.ui64Offset + aReg.ui64Size ) ) { continue; }
				std::wstring wsType;
				switch ( aReg.ui8Kind ) {
					case MX_RK_HEADERS : { wsType = _DEC_WS_69DEADF7_Header; break; }
					case MX_RK_SECTION : { wsType = AccessText( aReg.ui32Characteristics ); break; }
					case MX_RK_CERTIFICATES : { wsType = _DEC_WS_951720A7_Certificates; break; }
					case MX_RK_TRAILING : { wsType = _DEC_WS_866D2052_Trailing; break; }
					default : { wsType = _DEC_WS_A677698D_Gap; }
				}
				tTable.vRows.push_back( { aReg.wsName, HexOff( aReg.ui64Offset ), DecNum( aReg.ui64Size ), Fixed( aReg.dEntropy, 4 ), Fixed( aReg.dMin, 4 ), Fixed( aReg.dMean, 4 ),
					Fixed( aReg.dMax, 4 ), DecNum( aReg.sWindows ), wsType } );
			}
			vTables.push_back( std::move( tTable ) );
		}
		if ( _eExport.ui32Include & (MX_EI_HIGH | MX_EI_LOW) ) {
			MX_TABLE tTable;
			tTable.wsTitle = _DEC_WS_5971C032_Entropy_runs;
			tTable.wsKey = _DEC_WS_803A7B1F_runs;
			tTable.vColumns = { _DEC_WS_2C8A369B_Class, _DEC_WS_5EB87A8B_Start, _DEC_WS_38B17551_End, _DEC_WS_06D19B84_Length, _DEC_WS_2C5ABC07_Windows, _DEC_WS_D0CA408E_Mean, _DEC_WS_08CEF440_Region };
			tTable.vKeys = { _DEC_WS_ED4B199F_class, _DEC_WS_9F79558F_start, _DEC_WS_00FC33B1_end, _DEC_WS_017D9EB2_length, _DEC_WS_E3E7859B_windows, _DEC_WS_70F8EFB0_mean, _DEC_WS_0F62F176_region };
			tTable.vNumeric = { false, false, false, true, true, true, false };
			for ( const auto & aRun : Runs( rRes.vWindows, _esSource.dLow, _esSource.dHigh, vRegions ) ) {
				if ( !fClassFilter( aRun.ui8Class ) || !fIn( aRun.ui64Start, aRun.ui64End ) ) { continue; }
				tTable.vRows.push_back( { ClassName( aRun.ui8Class ), HexOff( aRun.ui64Start ), HexOff( aRun.ui64End ), DecNum( aRun.ui64End - aRun.ui64Start ), DecNum( aRun.sCount ),
					Fixed( aRun.dMean, 4 ), aRun.sRegion < vRegions.size() ? vRegions[aRun.sRegion].wsName : std::wstring( _DEC_WS_72BA7363_Multiple_regions ) } );
			}
			vTables.push_back( std::move( tTable ) );
		}
		if ( _eExport.ui32Include & MX_EI_HISTOGRAMS ) {
			for ( const auto & aHist : _esSource.vHistograms ) {
				MX_TABLE tTable;
				tTable.wsTitle = _DEC_WS_1A3E1564_Byte_distribution__ + aHist.first;
				tTable.wsKey = aHist.first;
				tTable.vColumns = { _DEC_WS_3DF23550_Byte, _DEC_WS_44186B66_Count, _DEC_WS_A48E3AB0_Frequency };
				tTable.vKeys = { _DEC_WS_9DC09A6E_byte, _DEC_WS_85D94462_count, _DEC_WS_267FB813_frequency };
				tTable.vNumeric = { false, true, true };
				for ( uint32_t B = 0; B < 256; ++B ) {
					const double dF = aHist.second.ui64Total ? double( aHist.second.ui64Counts[B] ) / double( aHist.second.ui64Total ) : 0.0;
					std::wstring wsByte = HexOff( B );
					wsByte = _DEC_WS_C041DD02_0x + wsByte.substr( wsByte.size() - 2 );
					tTable.vRows.push_back( { wsByte, DecNum( aHist.second.ui64Counts[B] ), Fixed( dF, 6 ) } );
				}
				vTables.push_back( std::move( tTable ) );
			}
		}

		if ( bSep ) {
			auto fLine = [&]( const std::vector<std::wstring> &_vCells ) {
				for ( size_t I = 0; I < _vCells.size(); ++I ) {
					if ( I ) { wsOut.push_back( wcSep ); }
					wsOut += CsvField( _vCells[I], wcSep );
				}
				wsOut += wsNl;
			};
			auto fPairs = [&]( const std::wstring &_wsTitle, const std::vector<std::pair<std::wstring, std::wstring>> &_vPairs ) {
				if ( _vPairs.empty() ) { return; }
				fLine( { std::wstring( 1, L'#' ) + std::wstring( 1, L' ' ) + _wsTitle } );
				fLine( { _DEC_WS_9A346A5C_Field, _DEC_WS_DCB67730_Value } );
				for ( auto & aP : _vPairs ) { fLine( { aP.first, aP.second } ); }
				wsOut += wsNl;
			};
			fPairs( _DEC_WS_01955FFF_Summary, vSummary );
			fPairs( _DEC_WS_49CE4B2E_Parameters, vParams );
			for ( auto & aT : vTables ) {
				fLine( { std::wstring( 1, L'#' ) + std::wstring( 1, L' ' ) + aT.wsTitle } );
				fLine( aT.vColumns );
				for ( auto & aR : aT.vRows ) { fLine( aR ); }
				wsOut += wsNl;
			}
		}
		else if ( ui32F == MX_EF_JSON ) {
			const std::wstring wsInd = std::wstring( 2, L' ' );
			std::vector<std::wstring> vParts;
			auto fObject = [&]( const std::wstring &_wsKey, const std::vector<std::pair<std::wstring, std::wstring>> &_vPairs, const std::vector<bool> &_vNumeric ) {
				std::wstring wsObj = wsInd + JsonString( _wsKey ) + _DEC_WS_84EE3542____ + wsNl;
				for ( size_t I = 0; I < _vPairs.size(); ++I ) {
					const bool bNum = I < _vNumeric.size() && _vNumeric[I];
					wsObj += wsInd + wsInd + JsonString( _vPairs[I].first ) + _DEC_WS_5F1EEC4E___ + (bNum ? _vPairs[I].second : JsonString( _vPairs[I].second )) + (I + 1 < _vPairs.size() ? _DEC_WS_E0DA836E__ : std::wstring()) + wsNl;
				}
				wsObj += wsInd + std::wstring( 1, L'}' );
				vParts.push_back( wsObj );
			};
			if ( vSummary.size() ) { fObject( _DEC_WS_CE286663_summary, vSummary, { false, true, true, false, true, true, true, true, true } ); }
			if ( vParams.size() ) { fObject( _DEC_WS_069348FE_parameters, vParams, { true, true, false, true, true, false, false, false } ); }
			std::vector<std::wstring> vHistParts;
			for ( auto & aT : vTables ) {
				std::wstring wsArr;
				for ( size_t R = 0; R < aT.vRows.size(); ++R ) {
					wsArr += wsInd + wsInd + std::wstring( 1, L'{' ) + std::wstring( 1, L' ' );
					for ( size_t C = 0; C < aT.vRows[R].size() && C < aT.vKeys.size(); ++C ) {
						if ( C ) { wsArr += _DEC_WS_43865999___; }
						wsArr += JsonString( aT.vKeys[C] ) + _DEC_WS_5F1EEC4E___ + (aT.vNumeric[C] ? aT.vRows[R][C] : JsonString( aT.vRows[R][C] ));
					}
					wsArr += std::wstring( 1, L' ' ) + std::wstring( 1, L'}' ) + (R + 1 < aT.vRows.size() ? _DEC_WS_E0DA836E__ : std::wstring()) + wsNl;
				}
				vParts.push_back( wsInd + JsonString( aT.wsKey ) + _DEC_WS_BF80158A____ + wsNl + wsArr + wsInd + std::wstring( 1, L']' ) );
			}
			wsOut = std::wstring( 1, L'{' ) + wsNl;
			for ( size_t I = 0; I < vParts.size(); ++I ) { wsOut += vParts[I] + (I + 1 < vParts.size() ? _DEC_WS_E0DA836E__ : std::wstring()) + wsNl; }
			wsOut += std::wstring( 1, L'}' ) + wsNl;
		}
		else {
			auto fPad = []( const std::wstring &_wsText, size_t _sW, bool _bRight ) {
				if ( _wsText.size() >= _sW ) { return _wsText; }
				return _bRight ? std::wstring( _sW - _wsText.size(), L' ' ) + _wsText : _wsText + std::wstring( _sW - _wsText.size(), L' ' );
			};
			auto fPairs = [&]( const std::wstring &_wsTitle, const std::vector<std::pair<std::wstring, std::wstring>> &_vPairs ) {
				if ( _vPairs.empty() ) { return; }
				wsOut += _wsTitle + wsNl;
				size_t sW = 0;
				for ( auto & aP : _vPairs ) { sW = std::max( sW, aP.first.size() ); }
				for ( auto & aP : _vPairs ) { wsOut += std::wstring( 2, L' ' ) + fPad( aP.first + _DEC_WS_140E363F__, sW + 2, false ) + aP.second + wsNl; }
				wsOut += wsNl;
			};
			wsOut += _DEC_WS_77E25D9C_Entropy_analysis + wsNl + wsNl;
			fPairs( _DEC_WS_01955FFF_Summary, vSummary );
			fPairs( _DEC_WS_49CE4B2E_Parameters, vParams );
			for ( auto & aT : vTables ) {
				wsOut += aT.wsTitle + wsNl;
				std::vector<size_t> vW( aT.vColumns.size() );
				for ( size_t C = 0; C < vW.size(); ++C ) { vW[C] = aT.vColumns[C].size(); }
				for ( auto & aR : aT.vRows ) {
					for ( size_t C = 0; C < vW.size() && C < aR.size(); ++C ) { vW[C] = std::max( vW[C], aR[C].size() ); }
				}
				auto fRow = [&]( const std::vector<std::wstring> &_vCells ) {
					wsOut += std::wstring( 2, L' ' );
					for ( size_t C = 0; C < vW.size() && C < _vCells.size(); ++C ) { wsOut += fPad( _vCells[C], vW[C], aT.vNumeric[C] ) + std::wstring( 2, L' ' ); }
					while ( wsOut.size() && wsOut.back() == L' ' ) { wsOut.pop_back(); }
					wsOut += wsNl;
				};
				fRow( aT.vColumns );
				for ( auto & aR : aT.vRows ) { fRow( aR ); }
				if ( aT.vRows.empty() ) { wsOut += std::wstring( 2, L' ' ) + _DEC_WS_070BE925__none_ + wsNl; }
				wsOut += wsNl;
			}
		}
		return wsOut;
	}

	/**
	 * Draws the entropy graph of a range as SVG.
	 *
	 * \param _esSource The data.
	 * \param _ui32Width The width.
	 * \param _ui32Height The height.
	 * \return Returns the SVG document.
	 **/
	std::wstring CPeEntropy::ExportSvg( const MX_EXPORT_SOURCE &_esSource, uint32_t _ui32Width, uint32_t _ui32Height ) {
		const uint32_t ui32W = std::clamp<uint32_t>( _ui32Width, 320, 8000 );
		const uint32_t ui32H = std::clamp<uint32_t>( _ui32Height, 200, 4000 );
		const std::wstring wsNl = std::wstring( { L'\r', L'\n' } );
		const double dLeft = 48.0, dRight = double( ui32W ) - 16.0, dTop = 36.0;
		const double dPlotBottom = double( ui32H ) - 78.0;
		const double dHeatTop = dPlotBottom + 8.0, dHeatBottom = dHeatTop + 12.0;
		const double dRegTop = dHeatBottom + 4.0, dRegBottom = dRegTop + 16.0;
		const uint64_t ui64R0 = _esSource.ui64RangeStart;
		const uint64_t ui64R1 = std::max( _esSource.ui64RangeEnd, _esSource.ui64RangeStart + 1 );
		auto fX = [&]( uint64_t _ui64Off ) { return dLeft + (dRight - dLeft) * double( std::clamp( _ui64Off, ui64R0, ui64R1 ) - ui64R0 ) / double( ui64R1 - ui64R0 ); };
		auto fY = [&]( double _dH ) { return dPlotBottom - (dPlotBottom - dTop) * std::clamp( _dH, 0.0, 8.0 ) / 8.0; };
		auto fNum = [&]( double _dV ) { return Fixed( _dV, 1 ); };
		const std::wstring wsLow = _DEC_WS_24E43326__3FA66B, wsMid = _DEC_WS_2926C1EF__5B9BD5, wsHigh = _DEC_WS_C2F49D85__E08A3C;
		std::wstring wsOut = _DEC_WS_5AFC4247___xml_version__1_0__encoding__UTF_8___ + wsNl;
		wsOut += _DEC_WS_FA30C5F6__svg_xmlns__http___www_w3_org_2000_svg__width__ + DecNum( ui32W ) + _DEC_WS_701B3D4A___height__ + DecNum( ui32H ) + _DEC_WS_52EC5327___viewBox__0_0_ + DecNum( ui32W ) +
			_DEC_WS_E96CCF45__ + DecNum( ui32H ) + _DEC_WS_0DBAD957___font_family__Segoe_UI__Arial__sans_serif__font_size__11__ + wsNl;
		wsOut += _DEC_WS_BB4E65A4__rect_width__100___height__100___fill___FFFFFF___ + wsNl;
		wsOut += _DEC_WS_018979E0__text_x__ + fNum( dLeft ) + _DEC_WS_BD83906A___y__20__font_size__13__font_weight__bold__fill___1F2328__ + XmlEscape( _DEC_WS_33DC2C9B_Entropy_by_file_offset + std::wstring( 1, wchar_t( 0x2002 ) ) + _esSource.wsRangeName ) + _DEC_WS_D42F7E34___text_ + wsNl;
		for ( int I = 0; I <= 8; I += 2 ) {
			const double dY = fY( double( I ) );
			wsOut += _DEC_WS_E207BFB4__line_x1__ + fNum( dLeft ) + _DEC_WS_96D6264D___y1__ + fNum( dY ) + _DEC_WS_2C2CFF71___x2__ + fNum( dRight ) + _DEC_WS_94909814___y2__ + fNum( dY ) + _DEC_WS_E0AC27C1___stroke___E5E7EB___ + wsNl;
			wsOut += _DEC_WS_018979E0__text_x__ + fNum( dLeft - 8.0 ) + _DEC_WS_8133053D___y__ + fNum( dY + 4.0 ) + _DEC_WS_3A850EC8___text_anchor__end__fill___57606A__ + DecNum( uint64_t( I ) ) + _DEC_WS_D42F7E34___text_ + wsNl;
		}
		const std::pair<double, std::wstring> pThresh[2] = { { _esSource.dLow, wsLow }, { _esSource.dHigh, wsHigh } };
		for ( auto & aT : pThresh ) {
			const double dY = fY( aT.first );
			wsOut += _DEC_WS_E207BFB4__line_x1__ + fNum( dLeft ) + _DEC_WS_96D6264D___y1__ + fNum( dY ) + _DEC_WS_2C2CFF71___x2__ + fNum( dRight ) + _DEC_WS_94909814___y2__ + fNum( dY ) + _DEC_WS_C653587D___stroke__ + aT.second +
				_DEC_WS_4DF14780___stroke_dasharray__5_4___ + wsNl;
		}
		static const std::vector<MX_REGION> s_vNone;
		const std::vector<MX_REGION> & vRegions = _esSource.pvRegions ? (*_esSource.pvRegions) : s_vNone;
		for ( const auto & aReg : vRegions ) {
			const uint64_t ui64A = aReg.ui64Offset, ui64B = aReg.ui64Offset + aReg.ui64Size;
			if ( ui64B <= ui64R0 || ui64A >= ui64R1 ) { continue; }
			const double dX0 = fX( ui64A ), dX1 = fX( ui64B );
			const std::wstring wsFill = aReg.ui8Kind == MX_RK_SECTION ? _DEC_WS_2926C1EF__5B9BD5 : (aReg.ui8Kind == MX_RK_HEADERS ? _DEC_WS_75933486__8B5CF6 : (aReg.ui8Kind == MX_RK_CERTIFICATES ? _DEC_WS_974DD047__E5534B : _DEC_WS_2C4776F3__9CA3AF));
			wsOut += _DEC_WS_AEF7823F__rect_x__ + fNum( dX0 ) + _DEC_WS_8133053D___y__ + fNum( dRegTop ) + _DEC_WS_FE12A8AE___width__ + fNum( std::max( dX1 - dX0, 0.5 ) ) + _DEC_WS_701B3D4A___height__ + fNum( dRegBottom - dRegTop ) +
				_DEC_WS_EC7CF3EB___fill__ + wsFill + _DEC_WS_9BA60E22___fill_opacity__0_55___ + wsNl;
			if ( ui64A > ui64R0 ) {
				wsOut += _DEC_WS_E207BFB4__line_x1__ + fNum( dX0 ) + _DEC_WS_96D6264D___y1__ + fNum( dTop ) + _DEC_WS_2C2CFF71___x2__ + fNum( dX0 ) + _DEC_WS_94909814___y2__ + fNum( dRegBottom ) + _DEC_WS_99BE34FE___stroke___9CA3AF__stroke_dasharray__2_3___ + wsNl;
			}
			if ( dX1 - dX0 > double( aReg.wsName.size() ) * 6.5 + 6.0 ) {
				wsOut += _DEC_WS_018979E0__text_x__ + fNum( dX0 + 4.0 ) + _DEC_WS_8133053D___y__ + fNum( dRegBottom - 4.0 ) + _DEC_WS_74CD9B6D___fill___1F2328__ + XmlEscape( aReg.wsName ) + _DEC_WS_D42F7E34___text_ + wsNl;
			}
		}
		if ( _esSource.prResult ) {
			const auto & vWin = _esSource.prResult->vWindows;
			const uint32_t ui32Cols = uint32_t( std::max( dRight - dLeft, 1.0 ) );
			std::vector<double> vSum( ui32Cols, 0.0 );
			std::vector<uint32_t> vCount( ui32Cols, 0 );
			for ( const auto & aW : vWin ) {
				const uint64_t ui64Mid = aW.ui64Offset + aW.ui32Size / 2;
				if ( ui64Mid < ui64R0 || ui64Mid >= ui64R1 ) { continue; }
				const uint32_t ui32C = std::min<uint32_t>( uint32_t( double( ui64Mid - ui64R0 ) / double( ui64R1 - ui64R0 ) * ui32Cols ), ui32Cols - 1 );
				vSum[ui32C] += aW.fEntropy;
				++vCount[ui32C];
			}
			std::wstring wsPoints;
			for ( uint32_t C = 0; C < ui32Cols; ++C ) {
				if ( !vCount[C] ) { continue; }
				const double dH = vSum[C] / vCount[C];
				const double dX = dLeft + C + 0.5;
				wsPoints += fNum( dX ) + std::wstring( 1, L',' ) + fNum( fY( dH ) ) + std::wstring( 1, L' ' );
				const uint8_t ui8Class = Classify( dH, _esSource.dLow, _esSource.dHigh );
				wsOut += _DEC_WS_AEF7823F__rect_x__ + fNum( dLeft + C ) + _DEC_WS_8133053D___y__ + fNum( dHeatTop ) + _DEC_WS_60A1C7E8___width__1__height__ + fNum( dHeatBottom - dHeatTop ) + _DEC_WS_EC7CF3EB___fill__ +
					(ui8Class == MX_C_LOW ? wsLow : (ui8Class == MX_C_HIGH ? wsHigh : wsMid)) + _DEC_WS_113EACB1____ + wsNl;
			}
			if ( wsPoints.size() ) { wsOut += _DEC_WS_D796E502__polyline_fill__none__stroke___3B82F6__stroke_width__1_5__points__ + wsPoints + _DEC_WS_113EACB1____ + wsNl; }
		}
		for ( int I = 0; I <= 3; ++I ) {
			const uint64_t ui64Off = ui64R0 + (ui64R1 - ui64R0) * uint64_t( I ) / 3;
			const double dX = fX( ui64Off );
			const std::wstring wsAnchor = I == 0 ? _DEC_WS_9F79558F_start : (I == 3 ? _DEC_WS_00FC33B1_end : _DEC_WS_9E801ACF_middle);
			wsOut += _DEC_WS_018979E0__text_x__ + fNum( dX ) + _DEC_WS_8133053D___y__ + fNum( dRegBottom + 16.0 ) + _DEC_WS_100AC44A___text_anchor__ + wsAnchor + _DEC_WS_B872BD43___fill___57606A__font_family__Consolas__monospace__ +
				HexOff( ui64Off ) + _DEC_WS_D42F7E34___text_ + wsNl;
		}
		wsOut += _DEC_WS_018979E0__text_x__ + fNum( dRight ) + _DEC_WS_2334A636___y__20__text_anchor__end__fill___57606A__ + XmlEscape( _DEC_WS_DE38BC49_Window_ + DecNum( _esSource.prResult ? _esSource.prResult->pParams.ui32Window : 0 ) +
			_DEC_WS_0ED2A8D6__B__stride_ + DecNum( _esSource.prResult ? _esSource.prResult->ui32Stride : 0 ) + _DEC_WS_27B6810D__B__thresholds_ + Fixed( _esSource.dLow, 1 ) + _DEC_WS_EE7E8757____ + Fixed( _esSource.dHigh, 1 ) ) + _DEC_WS_D42F7E34___text_ + wsNl;
		wsOut += _DEC_WS_43C025FB___svg_ + wsNl;
		return wsOut;
	}

	/**
	 * Compresses data with deflate in a zlib stream.
	 *
	 * \param _pui8Data The data.
	 * \param _sSize The number of bytes.
	 * \return Returns the zlib stream.
	 **/
	std::vector<uint8_t> CPeEntropy::Zlib( const uint8_t * _pui8Data, size_t _sSize ) {
		CBitWriter bwOut;
		bwOut.m_vOut.reserve( _sSize / 4 + 64 );
		bwOut.m_vOut.push_back( 0x78 );
		bwOut.m_vOut.push_back( 0x01 );
		bwOut.Bits( 1, 1 );
		bwOut.Bits( 1, 2 );
		const uint32_t ui32HashSize = 1 << 15;
		const size_t sWindow = 32768;
		std::vector<int64_t> vHead( ui32HashSize, -1 );
		std::vector<int64_t> vPrev( sWindow, -1 );
		auto fHash = [&]( size_t _sPos ) {
			const uint32_t ui32V = uint32_t( _pui8Data[_sPos] ) | (uint32_t( _pui8Data[_sPos+1] ) << 8) | (uint32_t( _pui8Data[_sPos+2] ) << 16);
			return (ui32V * 2654435761U) >> 17;
		};
		auto fInsert = [&]( size_t _sPos ) {
			if ( _sPos + 2 >= _sSize ) { return; }
			const uint32_t ui32H = fHash( _sPos );
			vPrev[_sPos % sWindow] = vHead[ui32H];
			vHead[ui32H] = int64_t( _sPos );
		};
		size_t sPos = 0;
		while ( sPos < _sSize ) {
			uint32_t ui32BestLen = 0, ui32BestDist = 0;
			if ( sPos + 2 < _sSize ) {
				int64_t i64Cand = vHead[fHash( sPos )];
				uint32_t ui32Chain = 48;
				const size_t sMax = std::min<size_t>( 258, _sSize - sPos );
				while ( i64Cand >= 0 && ui32Chain-- ) {
					const size_t sCand = size_t( i64Cand );
					if ( sPos - sCand > sWindow - 1 || sCand >= sPos ) { break; }
					if ( _pui8Data[sCand + ui32BestLen] == _pui8Data[sPos + ui32BestLen] || !ui32BestLen ) {
						size_t sLen = 0;
						while ( sLen < sMax && _pui8Data[sCand + sLen] == _pui8Data[sPos + sLen] ) { ++sLen; }
						if ( sLen > ui32BestLen ) {
							ui32BestLen = uint32_t( sLen );
							ui32BestDist = uint32_t( sPos - sCand );
							if ( sLen == sMax ) { break; }
						}
					}
					const int64_t i64Next = vPrev[sCand % sWindow];
					if ( i64Next >= i64Cand ) { break; }
					i64Cand = i64Next;
				}
			}
			if ( ui32BestLen >= 3 ) {
				WriteMatch( bwOut, ui32BestLen, ui32BestDist );
				for ( uint32_t I = 0; I < ui32BestLen; ++I ) { fInsert( sPos + I ); }
				sPos += ui32BestLen;
			}
			else {
				FixedLiteral( bwOut, _pui8Data[sPos] );
				fInsert( sPos );
				++sPos;
			}
		}
		FixedLiteral( bwOut, 256 );
		bwOut.Flush();
		uint32_t ui32A = 1, ui32B = 0;
		for ( size_t I = 0; I < _sSize; ++I ) {
			ui32A = (ui32A + _pui8Data[I]) % 65521;
			ui32B = (ui32B + ui32A) % 65521;
		}
		const uint32_t ui32Adler = (ui32B << 16) | ui32A;
		bwOut.m_vOut.push_back( uint8_t( ui32Adler >> 24 ) );
		bwOut.m_vOut.push_back( uint8_t( ui32Adler >> 16 ) );
		bwOut.m_vOut.push_back( uint8_t( ui32Adler >> 8 ) );
		bwOut.m_vOut.push_back( uint8_t( ui32Adler ) );
		return bwOut.m_vOut;
	}

	/**
	 * Encodes an image as PNG.
	 *
	 * \param _pui8Rgb Rows of RGB pixels, top first.
	 * \param _ui32Width The width.
	 * \param _ui32Height The height.
	 * \return Returns the PNG file.
	 **/
	std::vector<uint8_t> CPeEntropy::EncodePng( const uint8_t * _pui8Rgb, uint32_t _ui32Width, uint32_t _ui32Height ) {
		std::vector<uint8_t> vRet;
		if ( !_pui8Rgb || !_ui32Width || !_ui32Height || _ui32Width > 16384 || _ui32Height > 16384 ) { return vRet; }
		const size_t sStride = size_t( _ui32Width ) * 3;
		std::vector<uint8_t> vRaw;
		vRaw.reserve( (sStride + 1) * _ui32Height );
		std::vector<uint8_t> vBest( sStride ), vTry( sStride );
		for ( uint32_t Y = 0; Y < _ui32Height; ++Y ) {
			const uint8_t * pui8Row = _pui8Rgb + sStride * Y;
			const uint8_t * pui8Up = Y ? pui8Row - sStride : nullptr;
			uint64_t ui64BestScore = UINT64_MAX;
			uint8_t ui8BestFilter = 0;
			for ( uint8_t F = 0; F < 3; ++F ) {
				if ( F == 2 && !pui8Up ) { continue; }
				uint64_t ui64Score = 0;
				for ( size_t X = 0; X < sStride; ++X ) {
					uint8_t ui8V = pui8Row[X];
					if ( F == 1 ) { ui8V = uint8_t( ui8V - (X >= 3 ? pui8Row[X-3] : 0) ); }
					else if ( F == 2 ) { ui8V = uint8_t( ui8V - pui8Up[X] ); }
					vTry[X] = ui8V;
					ui64Score += ui8V < 128 ? ui8V : 256 - ui8V;
				}
				if ( ui64Score < ui64BestScore ) {
					ui64BestScore = ui64Score;
					ui8BestFilter = F;
					vBest.swap( vTry );
				}
			}
			vRaw.push_back( ui8BestFilter );
			vRaw.insert( vRaw.end(), vBest.begin(), vBest.end() );
		}
		static const uint8_t s_ui8Sig[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
		vRet.assign( s_ui8Sig, s_ui8Sig + 8 );
		std::vector<uint8_t> vHdr = {
			uint8_t( _ui32Width >> 24 ), uint8_t( _ui32Width >> 16 ), uint8_t( _ui32Width >> 8 ), uint8_t( _ui32Width ),
			uint8_t( _ui32Height >> 24 ), uint8_t( _ui32Height >> 16 ), uint8_t( _ui32Height >> 8 ), uint8_t( _ui32Height ),
			8, 2, 0, 0, 0 };
		static const char s_cIhdr[4] = { 0x49, 0x48, 0x44, 0x52 };
		static const char s_cIdat[4] = { 0x49, 0x44, 0x41, 0x54 };
		static const char s_cIend[4] = { 0x49, 0x45, 0x4E, 0x44 };
		PngChunk( vRet, s_cIhdr, vHdr );
		PngChunk( vRet, s_cIdat, Zlib( vRaw.data(), vRaw.size() ) );
		PngChunk( vRet, s_cIend, std::vector<uint8_t>() );
		return vRet;
	}

}	// namespace mx
