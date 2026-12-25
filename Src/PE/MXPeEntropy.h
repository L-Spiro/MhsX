#pragma once

#include "MXPeObject.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace mx {

	/**
	 * Class CPeEntropy
	 * \brief Shannon entropy analysis of a file: the physical regions of a PE file, sliding-window measurements over an analysis scope, byte
	 *	histograms, runs of high- or low-entropy windows, and exports (CSV, TSV, JSON, text, SVG, and PNG).  Nothing here depends on the user
	 *	interface; analysis reads the file through its own handle so it can run on a worker thread.
	 **/
	class CPeEntropy {
	public :
		// == Enumerations.
		/** Kinds of physical regions. */
		enum MX_REGION_KIND : uint8_t {
			MX_RK_HEADERS,												/**< The PE headers. */
			MX_RK_SECTION,												/**< Section raw data. */
			MX_RK_GAP,													/**< Bytes not assigned to any structure. */
			MX_RK_TRAILING,												/**< Data after the last section (the overlay), excluding certificates. */
			MX_RK_CERTIFICATES,											/**< The attribute certificate table. */
		};

		/** Entropy classes. */
		enum MX_CLASS : uint8_t {
			MX_C_LOW,
			MX_C_MIDDLE,
			MX_C_HIGH,
		};

		/** Export formats. */
		enum MX_FORMAT : uint32_t {
			MX_EF_CSV,
			MX_EF_TSV,
			MX_EF_JSON,
			MX_EF_TEXT,
			MX_EF_PNG,
			MX_EF_SVG,
		};

		/** Export contents (bits). */
		enum MX_INCLUDE : uint32_t {
			MX_EI_SUMMARY												= 1 << 0,
			MX_EI_PARAMETERS											= 1 << 1,
			MX_EI_WINDOWS												= 1 << 2,
			MX_EI_REGIONS												= 1 << 3,
			MX_EI_HIGH													= 1 << 4,
			MX_EI_LOW													= 1 << 5,
			MX_EI_HISTOGRAMS											= 1 << 6,
			MX_EI_ALL													= 0x7F,
		};

		/** Export ranges. */
		enum MX_EXPORT_RANGE : uint32_t {
			MX_ER_SCOPE,
			MX_ER_VISIBLE,
			MX_ER_REGION,
			MX_ER_WINDOW,
		};


		// == Constants.
		/** The most windows kept for one analysis; the stride is enlarged to stay under it. */
		static constexpr size_t											MAX_WINDOWS = 2 * 1024 * 1024;
		/** The largest window. */
		static constexpr uint32_t										MAX_WINDOW = 64 * 1024;


		// == Types.
		/** A byte histogram. */
		struct MX_HISTOGRAM {
			uint64_t													ui64Counts[256] = {};						/**< The number of each byte value. */
			uint64_t													ui64Total = 0;								/**< The number of bytes. */

			/**
			 * Gets the Shannon entropy.
			 *
			 * \return Returns the entropy in bits per byte.
			 **/
			double														Entropy() const;

			/**
			 * Counts the distinct byte values.
			 *
			 * \return Returns 0 to 256.
			 **/
			uint32_t													Distinct() const;

			/**
			 * Adds bytes.
			 *
			 * \param _pui8Data The bytes.
			 * \param _sSize The number of bytes.
			 **/
			void														Add( const uint8_t * _pui8Data, size_t _sSize );

			/**
			 * Adds another histogram.
			 *
			 * \param _hOther The histogram.
			 **/
			void														Add( const MX_HISTOGRAM &_hOther );
		};

		/** A physical region of the file. */
		struct MX_REGION {
			uint8_t														ui8Kind = MX_RK_GAP;						/**< The kind (MX_REGION_KIND). */
			size_t														sSection = SIZE_MAX;						/**< The section index (MX_RK_SECTION). */
			std::wstring												wsName;										/**< The name. */
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint64_t													ui64Size = 0;								/**< The size. */
			uint32_t													ui32Characteristics = 0;					/**< The section characteristics. */
			bool														bMapped = false;							/**< True if the bytes are mapped (headers and sections). */
			uint32_t													ui32Rva = 0;								/**< The RVA of the first byte (if mapped). */
			uint32_t													ui32MappedSize = 0;							/**< The number of mapped bytes from the start. */
			bool														bStats = false;								/**< True once the statistics below were calculated. */
			MX_HISTOGRAM												hHistogram;									/**< The histogram of the whole region. */
			double														dEntropy = 0.0;								/**< The entropy of the whole region. */
			double														dMin = 0.0;									/**< The lowest window entropy. */
			double														dMean = 0.0;								/**< The mean window entropy. */
			double														dMax = 0.0;									/**< The highest window entropy. */
			size_t														sWindows = 0;								/**< The number of windows within the region. */
		};

		/** One window measurement. */
		struct MX_WINDOW {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Size = 0;								/**< The number of bytes measured. */
			float														fEntropy = 0.0f;							/**< The entropy. */
		};

		/** Consecutive windows of one class. */
		struct MX_RUN {
			uint8_t														ui8Class = MX_C_HIGH;						/**< The class (MX_CLASS). */
			uint64_t													ui64Start = 0;								/**< The first file offset. */
			uint64_t													ui64End = 0;								/**< The file offset after the run. */
			size_t														sFirst = 0;									/**< The first window. */
			size_t														sCount = 0;									/**< The number of windows. */
			double														dMean = 0.0;								/**< The mean entropy of the windows. */
			size_t														sRegion = SIZE_MAX;							/**< The region containing the run, or SIZE_MAX if it spans several. */
		};

		/** Analysis parameters. */
		struct MX_PARAMS {
			uint64_t													ui64Start = 0;								/**< The first file offset of the scope. */
			uint64_t													ui64Size = 0;								/**< The size of the scope. */
			uint32_t													ui32Window = 1024;							/**< The nominal window size. */
			uint32_t													ui32StrideDiv = 2;							/**< The window divided by this is the stride (1, 2, or 4). */
			bool														bRegions = true;							/**< True to calculate the region statistics too. */
		};

		/** The result of an analysis. */
		struct MX_RESULT {
			bool														bOk = false;								/**< True if the analysis finished. */
			std::wstring												wsError;									/**< Why it failed. */
			MX_PARAMS													pParams;									/**< The parameters used. */
			uint32_t													ui32Stride = 0;								/**< The stride used. */
			bool														bStrideRaised = false;						/**< True if the stride was enlarged to limit the number of windows. */
			std::vector<MX_WINDOW>										vWindows;									/**< The windows of the scope. */
			MX_HISTOGRAM												hScope;										/**< The histogram of the scope. */
			double														dScope = 0.0;								/**< The entropy of the scope. */
			double														dMin = 0.0;									/**< The lowest window entropy. */
			double														dMax = 0.0;									/**< The highest window entropy. */
			bool														bRegions = false;							/**< True if the regions below have statistics. */
			std::vector<MX_REGION>										vRegions;									/**< The regions with statistics. */
			MX_HISTOGRAM												hFile;										/**< The histogram of the whole file. */
			double														dFile = 0.0;								/**< The entropy of the whole file. */
		};

		/** What to export. */
		struct MX_EXPORT {
			uint32_t													ui32Format = MX_EF_CSV;						/**< The format (MX_FORMAT). */
			uint32_t													ui32Include = MX_EI_ALL;					/**< The contents (MX_INCLUDE bits). */
			uint32_t													ui32Range = MX_ER_SCOPE;					/**< The range (MX_EXPORT_RANGE). */
		};

		/** The data an export is made from. */
		struct MX_EXPORT_SOURCE {
			std::wstring												wsFile;										/**< The file path. */
			uint64_t													ui64FileSize = 0;							/**< The size of the file. */
			const MX_RESULT *											prResult = nullptr;							/**< The analysis. */
			const std::vector<MX_REGION> *								pvRegions = nullptr;						/**< The regions with statistics. */
			double														dLow = 2.0;									/**< The low threshold. */
			double														dHigh = 7.5;								/**< The high threshold. */
			uint64_t													ui64RangeStart = 0;							/**< The export range. */
			uint64_t													ui64RangeEnd = 0;							/**< The end of the export range. */
			std::wstring												wsRangeName;								/**< A description of the range. */
			std::vector<std::pair<std::wstring, MX_HISTOGRAM>>			vHistograms;								/**< Byte distributions to include. */
		};


		// == Functions.
		/**
		 * Divides a PE file into physical regions: headers, sections, unassigned gaps, trailing data, and certificates.
		 *
		 * \param _poPe The PE file.
		 * \return Returns the regions in file order; together they cover the file exactly once.
		 **/
		static std::vector<MX_REGION>									BuildRegions( const CPeObject &_poPe );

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
		static bool														Analyze( const std::wstring &_wsPath, uint64_t _ui64FileSize, const std::vector<MX_REGION> &_vRegions, const MX_PARAMS &_pParams,
																			MX_RESULT &_rResult, const std::atomic<bool> &_abCancel, std::atomic<uint64_t> &_aui64Progress );

		/**
		 * Gets the number of bytes Analyze() reads.
		 *
		 * \param _ui64FileSize The size of the file.
		 * \param _pParams The parameters.
		 * \return Returns the number of bytes.
		 **/
		static uint64_t													WorkSize( uint64_t _ui64FileSize, const MX_PARAMS &_pParams );

		/**
		 * Reads bytes from a file.
		 *
		 * \param _wsPath The file.
		 * \param _ui64Offset The file offset.
		 * \param _sSize The number of bytes.
		 * \param _vData Receives the bytes.
		 * \return Returns true if every byte was read.
		 **/
		static bool														ReadBytes( const std::wstring &_wsPath, uint64_t _ui64Offset, size_t _sSize, std::vector<uint8_t> &_vData );

		/**
		 * Calculates the Shannon entropy of counts.
		 *
		 * \param _pui64Counts 256 counts.
		 * \param _ui64Total Their sum.
		 * \return Returns the entropy in bits per byte.
		 **/
		static double													Entropy( const uint64_t * _pui64Counts, uint64_t _ui64Total );

		/**
		 * Classifies an entropy.
		 *
		 * \param _dEntropy The entropy.
		 * \param _dLow The low threshold (inclusive).
		 * \param _dHigh The high threshold (inclusive).
		 * \return Returns the class (MX_CLASS).
		 **/
		static uint8_t													Classify( double _dEntropy, double _dLow, double _dHigh );

		/**
		 * Combines consecutive windows of the low or high class.
		 *
		 * \param _vWindows The windows.
		 * \param _dLow The low threshold.
		 * \param _dHigh The high threshold.
		 * \param _vRegions The regions, to name the region of each run.
		 * \return Returns the runs in file order.
		 **/
		static std::vector<MX_RUN>										Runs( const std::vector<MX_WINDOW> &_vWindows, double _dLow, double _dHigh, const std::vector<MX_REGION> &_vRegions );

		/**
		 * Finds the region that contains a range.
		 *
		 * \param _vRegions The regions.
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The size.
		 * \return Returns the region, or SIZE_MAX if the range spans several regions or none.
		 **/
		static size_t													RegionAt( const std::vector<MX_REGION> &_vRegions, uint64_t _ui64Offset, uint64_t _ui64Size );

		/**
		 * Finds the window nearest to a file offset.
		 *
		 * \param _vWindows The windows.
		 * \param _ui64Offset The file offset.
		 * \return Returns the window, or SIZE_MAX if there are none.
		 **/
		static size_t													NearestWindow( const std::vector<MX_WINDOW> &_vWindows, uint64_t _ui64Offset );

		/**
		 * Converts a file range to an RVA.
		 *
		 * \param _vRegions The regions.
		 * \param _ui64Offset The file offset.
		 * \param _ui64Size The size.
		 * \param _ui32Rva Receives the RVA.
		 * \return Returns true if the whole range lies in one mapped region.
		 **/
		static bool														OffsetToRva( const std::vector<MX_REGION> &_vRegions, uint64_t _ui64Offset, uint64_t _ui64Size, uint32_t &_ui32Rva );

		/**
		 * Gets the access text of section characteristics (for example "R-X").
		 *
		 * \param _ui32Characteristics The characteristics.
		 * \return Returns the text.
		 **/
		static std::wstring												AccessText( uint32_t _ui32Characteristics );

		/**
		 * Gets the name of a class.
		 *
		 * \param _ui8Class The class (MX_CLASS).
		 * \return Returns the name.
		 **/
		static std::wstring												ClassName( uint8_t _ui8Class );

		/**
		 * Formats an entropy with 3 decimals.
		 *
		 * \param _dEntropy The entropy.
		 * \return Returns the text.
		 **/
		static std::wstring												EntropyText( double _dEntropy );

		/**
		 * Builds a text export (CSV, TSV, JSON, or plain text).
		 *
		 * \param _eExport The options.
		 * \param _esSource The data.
		 * \return Returns the text.
		 **/
		static std::wstring												ExportText( const MX_EXPORT &_eExport, const MX_EXPORT_SOURCE &_esSource );

		/**
		 * Draws the entropy graph of a range as SVG.
		 *
		 * \param _esSource The data.
		 * \param _ui32Width The width.
		 * \param _ui32Height The height.
		 * \return Returns the SVG document.
		 **/
		static std::wstring												ExportSvg( const MX_EXPORT_SOURCE &_esSource, uint32_t _ui32Width, uint32_t _ui32Height );

		/**
		 * Encodes an image as PNG.
		 *
		 * \param _pui8Rgb Rows of RGB pixels, top first.
		 * \param _ui32Width The width.
		 * \param _ui32Height The height.
		 * \return Returns the PNG file.
		 **/
		static std::vector<uint8_t>										EncodePng( const uint8_t * _pui8Rgb, uint32_t _ui32Width, uint32_t _ui32Height );

		/**
		 * Compresses data with deflate in a zlib stream.
		 *
		 * \param _pui8Data The data.
		 * \param _sSize The number of bytes.
		 * \return Returns the zlib stream.
		 **/
		static std::vector<uint8_t>										Zlib( const uint8_t * _pui8Data, size_t _sSize );
	};

}	// namespace mx
