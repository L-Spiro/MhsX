#pragma once

#include "MXPeObject.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mx {

	/**
	 * Class CPeDotNet
	 * \brief Decodes the .NET (CLI) parts of a PE file: the CLI header, the metadata root and streams, every ECMA-335 metadata table, the
	 *	#Strings, #US, #GUID, and #Blob heaps, signatures, custom attributes, manifest resources (including the entries of .resources files),
	 *	the strong-name signature, v-table fix-ups, the ReadyToRun header, and IL method bodies.
	 **/
	class CPeDotNet {
	public :
		// == Enumerations.
		/** Metadata tables. */
		enum MX_TABLE_ID : uint8_t {
			MX_T_MODULE													= 0x00,
			MX_T_TYPEREF												= 0x01,
			MX_T_TYPEDEF												= 0x02,
			MX_T_FIELDPTR												= 0x03,
			MX_T_FIELD													= 0x04,
			MX_T_METHODPTR												= 0x05,
			MX_T_METHODDEF												= 0x06,
			MX_T_PARAMPTR												= 0x07,
			MX_T_PARAM													= 0x08,
			MX_T_INTERFACEIMPL											= 0x09,
			MX_T_MEMBERREF												= 0x0A,
			MX_T_CONSTANT												= 0x0B,
			MX_T_CUSTOMATTRIBUTE										= 0x0C,
			MX_T_FIELDMARSHAL											= 0x0D,
			MX_T_DECLSECURITY											= 0x0E,
			MX_T_CLASSLAYOUT											= 0x0F,
			MX_T_FIELDLAYOUT											= 0x10,
			MX_T_STANDALONESIG											= 0x11,
			MX_T_EVENTMAP												= 0x12,
			MX_T_EVENTPTR												= 0x13,
			MX_T_EVENT													= 0x14,
			MX_T_PROPERTYMAP											= 0x15,
			MX_T_PROPERTYPTR											= 0x16,
			MX_T_PROPERTY												= 0x17,
			MX_T_METHODSEMANTICS										= 0x18,
			MX_T_METHODIMPL												= 0x19,
			MX_T_MODULEREF												= 0x1A,
			MX_T_TYPESPEC												= 0x1B,
			MX_T_IMPLMAP												= 0x1C,
			MX_T_FIELDRVA												= 0x1D,
			MX_T_ENCLOG													= 0x1E,
			MX_T_ENCMAP													= 0x1F,
			MX_T_ASSEMBLY												= 0x20,
			MX_T_ASSEMBLYPROCESSOR										= 0x21,
			MX_T_ASSEMBLYOS												= 0x22,
			MX_T_ASSEMBLYREF											= 0x23,
			MX_T_ASSEMBLYREFPROCESSOR									= 0x24,
			MX_T_ASSEMBLYREFOS											= 0x25,
			MX_T_FILE													= 0x26,
			MX_T_EXPORTEDTYPE											= 0x27,
			MX_T_MANIFESTRESOURCE										= 0x28,
			MX_T_NESTEDCLASS											= 0x29,
			MX_T_GENERICPARAM											= 0x2A,
			MX_T_METHODSPEC												= 0x2B,
			MX_T_GENERICPARAMCONSTRAINT									= 0x2C,
			MX_T_KNOWN													= 0x2D,
			MX_T_MAX													= 0x40,
		};

		/** Column types. */
		enum MX_COLUMN_TYPE : uint8_t {
			MX_CT_U16,													/**< A 2-byte constant. */
			MX_CT_U32,													/**< A 4-byte constant. */
			MX_CT_STRING,												/**< An index into #Strings. */
			MX_CT_GUID,													/**< An index into #GUID. */
			MX_CT_BLOB,													/**< An index into #Blob. */
			MX_CT_TABLE,												/**< An index into a table. */
			MX_CT_CODED,												/**< A coded index. */
		};

		/** Coded index kinds. */
		enum MX_CODED_INDEX : uint8_t {
			MX_CI_TYPEDEFORREF,
			MX_CI_HASCONSTANT,
			MX_CI_HASCUSTOMATTRIBUTE,
			MX_CI_HASFIELDMARSHAL,
			MX_CI_HASDECLSECURITY,
			MX_CI_MEMBERREFPARENT,
			MX_CI_HASSEMANTICS,
			MX_CI_METHODDEFORREF,
			MX_CI_MEMBERFORWARDED,
			MX_CI_IMPLEMENTATION,
			MX_CI_CUSTOMATTRIBUTETYPE,
			MX_CI_RESOLUTIONSCOPE,
			MX_CI_TYPEORMETHODDEF,
			MX_CI_TOTAL,
		};

		/** CLI header flags. */
		enum MX_COMIMAGE_FLAGS : uint32_t {
			MX_CF_ILONLY												= 0x00000001,
			MX_CF_32BITREQUIRED											= 0x00000002,
			MX_CF_IL_LIBRARY											= 0x00000004,
			MX_CF_STRONGNAMESIGNED										= 0x00000008,
			MX_CF_NATIVE_ENTRYPOINT										= 0x00000010,
			MX_CF_TRACKDEBUGDATA										= 0x00010000,
			MX_CF_32BITPREFERRED										= 0x00020000,
		};

		/** The severity of a finding. */
		enum MX_SEVERITY : uint8_t {
			MX_S_ERROR,
			MX_S_WARNING,
			MX_S_INFO,
		};

		/** IL operand types. */
		enum MX_OPERAND : uint8_t {
			MX_O_NONE,
			MX_O_I1,
			MX_O_U1,
			MX_O_VAR1,
			MX_O_VAR2,
			MX_O_I4,
			MX_O_I8,
			MX_O_R4,
			MX_O_R8,
			MX_O_BR1,
			MX_O_BR4,
			MX_O_METHOD,
			MX_O_FIELD,
			MX_O_TYPE,
			MX_O_TOKEN,
			MX_O_STRING,
			MX_O_SIG,
			MX_O_SWITCH,
			MX_O_INVALID,
		};


		// == Types.
		/** A directory in the CLI header. */
		struct MX_DIR {
			uint32_t													ui32Rva = 0;								/**< The RVA. */
			uint32_t													ui32Size = 0;								/**< The size. */
		};

		/** The CLI header (IMAGE_COR20_HEADER). */
		struct MX_CLI_HEADER {
			uint64_t													ui64Offset = 0;								/**< The file offset. */
			uint32_t													ui32Cb = 0;									/**< The size of the header. */
			uint16_t													ui16Major = 0;								/**< The major runtime version. */
			uint16_t													ui16Minor = 0;								/**< The minor runtime version. */
			MX_DIR														dMetaData;									/**< The metadata. */
			uint32_t													ui32Flags = 0;								/**< MX_COMIMAGE_FLAGS. */
			uint32_t													ui32EntryPoint = 0;							/**< The entry-point token, or an RVA with MX_CF_NATIVE_ENTRYPOINT. */
			MX_DIR														dResources;									/**< The managed resources. */
			MX_DIR														dStrongName;								/**< The strong-name signature. */
			MX_DIR														dCodeManager;								/**< The code manager table (unused). */
			MX_DIR														dVTableFixups;								/**< The v-table fix-ups. */
			MX_DIR														dExportJumps;								/**< The export address table jumps (unused). */
			MX_DIR														dManagedNative;								/**< The managed native header (ReadyToRun). */
		};

		/** A metadata stream. */
		struct MX_STREAM {
			std::wstring												wsName;										/**< The name. */
			uint32_t													ui32Offset = 0;								/**< The offset from the metadata root. */
			uint32_t													ui32Size = 0;								/**< The size. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset. */
			uint64_t													ui64HeaderOffset = 0;						/**< The file offset of the stream header. */
			bool														bValid = false;								/**< True if the stream lies inside the metadata. */
		};

		/** A metadata table. */
		struct MX_TABLE {
			uint32_t													ui32Rows = 0;								/**< The number of rows. */
			uint32_t													ui32RowSize = 0;							/**< The size of a row. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset of the first row. */
			bool														bPresent = false;							/**< True if the table's bit is set. */
			bool														bSorted = false;							/**< True if the table is marked sorted. */
			std::vector<uint32_t>										vData;										/**< The column values, row by row. */
		};

		/** An entry of a .resources file. */
		struct MX_RESOURCE_ENTRY {
			std::wstring												wsName;										/**< The name. */
			std::wstring												wsType;										/**< The type. */
			uint32_t													ui32DataOffset = 0;							/**< The offset of the value in the data section. */
			uint32_t													ui32Size = 0;								/**< The size of the value (approximate for serialized types). */
		};

		/** A manifest resource. */
		struct MX_RESOURCE {
			uint32_t													ui32Row = 0;								/**< The ManifestResource row. */
			std::wstring												wsName;										/**< The name. */
			uint32_t													ui32Flags = 0;								/**< The flags (1 = public, 2 = private). */
			uint32_t													ui32Offset = 0;								/**< The offset in the resources directory. */
			bool														bEmbedded = false;							/**< True if the data is in this file. */
			std::wstring												wsLocation;									/**< The file or assembly that holds the data when not embedded. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset of the data (after the length). */
			uint32_t													ui32Size = 0;								/**< The size of the data. */
			bool														bValid = false;								/**< True if the data lies inside the file. */
			bool														bResourcesFile = false;						/**< True if the data is a .resources file. */
			std::vector<MX_RESOURCE_ENTRY>								vEntries;									/**< The entries of a .resources file. */
		};

		/** A v-table fix-up. */
		struct MX_VTFIXUP {
			uint32_t													ui32Rva = 0;								/**< The RVA of the slots. */
			uint16_t													ui16Count = 0;								/**< The number of slots. */
			uint16_t													ui16Type = 0;								/**< COR_VTABLE_* flags. */
		};

		/** A finding. */
		struct MX_FINDING {
			uint8_t														ui8Severity = MX_S_INFO;					/**< MX_SEVERITY. */
			std::wstring												wsText;										/**< The description. */
		};

		/** A custom attribute, decoded. */
		struct MX_ATTRIBUTE {
			uint32_t													ui32Row = 0;								/**< The CustomAttribute row. */
			uint32_t													ui32Parent = 0;								/**< The parent token. */
			std::wstring												wsType;										/**< The attribute type. */
			std::wstring												wsArguments;								/**< The arguments, or an empty string. */
			bool														bDecoded = false;							/**< True if the value blob was decoded. */
		};

		/** An exception-handling clause. */
		struct MX_EH_CLAUSE {
			uint32_t													ui32Flags = 0;								/**< 0 catch, 1 filter, 2 finally, 4 fault. */
			uint32_t													ui32TryOffset = 0;							/**< The start of the protected block. */
			uint32_t													ui32TryLength = 0;							/**< The length of the protected block. */
			uint32_t													ui32HandlerOffset = 0;						/**< The start of the handler. */
			uint32_t													ui32HandlerLength = 0;						/**< The length of the handler. */
			uint32_t													ui32Extra = 0;								/**< The class token (catch) or the filter offset (filter). */
		};

		/** A method body. */
		struct MX_METHOD_BODY {
			bool														bValid = false;								/**< True if the body was read. */
			bool														bTiny = false;								/**< True for a tiny header. */
			bool														bInitLocals = false;						/**< True if locals are zero-initialized. */
			uint16_t													ui16MaxStack = 8;							/**< The maximum stack depth. */
			uint32_t													ui32CodeSize = 0;							/**< The size of the IL. */
			uint32_t													ui32LocalSig = 0;							/**< The local-variable signature token. */
			uint32_t													ui32HeaderSize = 0;							/**< The size of the header. */
			uint64_t													ui64FileOffset = 0;							/**< The file offset of the header. */
			uint32_t													ui32TotalSize = 0;							/**< The size including extra sections. */
			std::vector<uint8_t>										vCode;										/**< The IL. */
			std::vector<MX_EH_CLAUSE>									vClauses;									/**< The exception-handling clauses. */
			std::wstring												wsError;									/**< Why the body could not be read. */
		};

		/** A decoded IL instruction. */
		struct MX_INSTRUCTION {
			uint32_t													ui32Offset = 0;								/**< The offset in the IL. */
			uint16_t													ui16Opcode = 0;								/**< The opcode (0xFExx for two-byte opcodes). */
			uint8_t														ui8Size = 1;								/**< The size including operands (switch tables can be larger; see ui32Size). */
			uint32_t													ui32Size = 1;								/**< The size including operands. */
			uint8_t														ui8Operand = MX_O_NONE;						/**< MX_OPERAND. */
			uint64_t													ui64Operand = 0;							/**< The raw operand. */
			std::vector<uint32_t>										vTargets;									/**< Branch targets. */
			std::wstring												wsOperand;									/**< The operand as text. */
		};

		/** Resolution context for generic parameters. */
		struct MX_CONTEXT {
			uint32_t													ui32Type = 0;								/**< The TypeDef row whose parameters !n refer to. */
			uint32_t													ui32Method = 0;								/**< The MethodDef row whose parameters !!n refer to. */
		};


		// == Functions.
		/**
		 * Decodes the .NET parts of a PE file.
		 *
		 * \param _poPe The PE file, which must remain valid while this object is used.
		 * \return Returns true if a CLI header was found.
		 **/
		bool															Load( const CPeObject &_poPe );

		/**
		 * Determines whether the file has a CLI header.
		 *
		 * \return Returns true if the file is a .NET assembly or module.
		 **/
		bool															Present() const { return m_bPresent; }

		/**
		 * Determines whether the metadata was decoded.
		 *
		 * \return Returns true if the tables stream was decoded.
		 **/
		bool															MetadataValid() const { return m_bTables; }

		/**
		 * Gets the CLI header.
		 *
		 * \return Returns the header.
		 **/
		const MX_CLI_HEADER &											Header() const { return m_chHeader; }

		/**
		 * Gets the version string of the metadata root.
		 *
		 * \return Returns the version (for example "v4.0.30319").
		 **/
		const std::wstring &											RuntimeVersion() const { return m_wsVersion; }

		/**
		 * Gets the metadata version.
		 *
		 * \param _ui16Major Receives the major version.
		 * \param _ui16Minor Receives the minor version.
		 **/
		void															MetadataVersion( uint16_t &_ui16Major, uint16_t &_ui16Minor ) const {
			_ui16Major = m_ui16MetaMajor;
			_ui16Minor = m_ui16MetaMinor;
		}

		/**
		 * Gets the file offset of the metadata root.
		 *
		 * \return Returns the offset.
		 **/
		uint64_t														MetadataOffset() const { return m_ui64MetaOffset; }

		/**
		 * Gets the size of the metadata.
		 *
		 * \return Returns the size in bytes.
		 **/
		uint64_t														MetadataSize() const { return m_vMeta.size(); }

		/**
		 * Gets the streams.
		 *
		 * \return Returns the streams.
		 **/
		const std::vector<MX_STREAM> &									Streams() const { return m_vStreams; }

		/**
		 * Gets the version of the tables stream.
		 *
		 * \param _ui8Major Receives the major version.
		 * \param _ui8Minor Receives the minor version.
		 **/
		void															TablesVersion( uint8_t &_ui8Major, uint8_t &_ui8Minor ) const {
			_ui8Major = m_ui8TablesMajor;
			_ui8Minor = m_ui8TablesMinor;
		}

		/**
		 * Gets the heap-size flags of the tables stream.
		 *
		 * \return Returns the flags.
		 **/
		uint8_t															HeapSizes() const { return m_ui8HeapSizes; }

		/**
		 * Determines whether the tables stream is uncompressed ("#-").
		 *
		 * \return Returns true for an uncompressed (edit-and-continue) stream.
		 **/
		bool															Uncompressed() const { return m_bUncompressed; }

		/**
		 * Gets a table.
		 *
		 * \param _ui8Table The table (MX_TABLE_ID).
		 * \return Returns the table (empty if the ID is out of range).
		 **/
		const MX_TABLE &												Table( uint8_t _ui8Table ) const;

		/**
		 * Gets the number of rows of a table.
		 *
		 * \param _ui8Table The table (MX_TABLE_ID).
		 * \return Returns the number of rows.
		 **/
		uint32_t														Rows( uint8_t _ui8Table ) const { return Table( _ui8Table ).ui32Rows; }

		/**
		 * Gets a value of a row.
		 *
		 * \param _ui8Table The table (MX_TABLE_ID).
		 * \param _ui32Row The 1-based row.
		 * \param _sColumn The column.
		 * \return Returns the value, or 0 if out of range.
		 **/
		uint32_t														Value( uint8_t _ui8Table, uint32_t _ui32Row, size_t _sColumn ) const;

		/**
		 * Gets a cell as text.
		 *
		 * \param _ui8Table The table (MX_TABLE_ID).
		 * \param _ui32Row The 1-based row.
		 * \param _sColumn The column.
		 * \return Returns the text.
		 **/
		std::wstring													CellText( uint8_t _ui8Table, uint32_t _ui32Row, size_t _sColumn ) const;

		/**
		 * Gets a short description of a row (for example the full name of a type).
		 *
		 * \param _ui8Table The table (MX_TABLE_ID).
		 * \param _ui32Row The 1-based row.
		 * \return Returns the description.
		 **/
		std::wstring													RowName( uint8_t _ui8Table, uint32_t _ui32Row ) const;

		/**
		 * Gets the findings.
		 *
		 * \return Returns the findings.
		 **/
		const std::vector<MX_FINDING> &									Findings() const { return m_vFindings; }

		/**
		 * Gets a string from #Strings.
		 *
		 * \param _ui32Index The index.
		 * \return Returns the string.
		 **/
		std::wstring													String( uint32_t _ui32Index ) const;

		/**
		 * Gets a string from #US.
		 *
		 * \param _ui32Index The index.
		 * \param _bValid Receives true if the index is valid.
		 * \return Returns the string.
		 **/
		std::wstring													UserString( uint32_t _ui32Index, bool &_bValid ) const;

		/**
		 * Gets a GUID from #GUID.
		 *
		 * \param _ui32Index The 1-based index.
		 * \return Returns the GUID as text, or an empty string.
		 **/
		std::wstring													GuidText( uint32_t _ui32Index ) const;

		/**
		 * Gets a blob from #Blob.
		 *
		 * \param _ui32Index The index.
		 * \param _vBlob Receives the bytes.
		 * \return Returns true if the index is valid.
		 **/
		bool															Blob( uint32_t _ui32Index, std::vector<uint8_t> &_vBlob ) const;

		/**
		 * Gets the bytes of a stream.
		 *
		 * \param _wsName The stream name.
		 * \param _ui32Size Receives the size.
		 * \return Returns the bytes, or nullptr.
		 **/
		const uint8_t *													StreamData( const std::wstring &_wsName, uint32_t &_ui32Size ) const;

		/**
		 * Gets the full name of a type token (TypeDef, TypeRef, or TypeSpec).
		 *
		 * \param _ui32Token The token.
		 * \return Returns the name.
		 **/
		std::wstring													TypeName( uint32_t _ui32Token ) const;

		/**
		 * Gets the full name of a TypeDef.
		 *
		 * \param _ui32Row The 1-based row.
		 * \param _bNamespace True to include the namespace.
		 * \return Returns the name.
		 **/
		std::wstring													TypeDefName( uint32_t _ui32Row, bool _bNamespace ) const;

		/**
		 * Gets a description of any token.
		 *
		 * \param _ui32Token The token.
		 * \return Returns the description.
		 **/
		std::wstring													TokenText( uint32_t _ui32Token ) const;

		/**
		 * Gets the signature of a method as text.
		 *
		 * \param _ui32Row The MethodDef row.
		 * \param _bNames True to include parameter names.
		 * \return Returns the signature, for example "int Parse(string s)".
		 **/
		std::wstring													MethodSignature( uint32_t _ui32Row, bool _bNames ) const;

		/**
		 * Gets the type of a field as text.
		 *
		 * \param _ui32Row The Field row.
		 * \return Returns the type.
		 **/
		std::wstring													FieldType( uint32_t _ui32Row ) const;

		/**
		 * Gets the type of a property as text.
		 *
		 * \param _ui32Row The Property row.
		 * \return Returns the type.
		 **/
		std::wstring													PropertyType( uint32_t _ui32Row ) const;

		/**
		 * Decodes a signature blob.
		 *
		 * \param _ui32Blob The blob index.
		 * \param _cContext The generic context.
		 * \return Returns the signature as text.
		 **/
		std::wstring													SignatureText( uint32_t _ui32Blob, const MX_CONTEXT &_cContext ) const;

		/**
		 * Gets the TypeDef that owns a method.
		 *
		 * \param _ui32Method The MethodDef row.
		 * \return Returns the TypeDef row, or 0.
		 **/
		uint32_t														MethodOwner( uint32_t _ui32Method ) const { return _ui32Method < m_vMethodOwner.size() ? m_vMethodOwner[_ui32Method] : 0; }

		/**
		 * Gets the TypeDef that owns a field.
		 *
		 * \param _ui32Field The Field row.
		 * \return Returns the TypeDef row, or 0.
		 **/
		uint32_t														FieldOwner( uint32_t _ui32Field ) const { return _ui32Field < m_vFieldOwner.size() ? m_vFieldOwner[_ui32Field] : 0; }

		/**
		 * Gets the enclosing type of a nested type.
		 *
		 * \param _ui32Type The TypeDef row.
		 * \return Returns the enclosing TypeDef row, or 0.
		 **/
		uint32_t														EnclosingType( uint32_t _ui32Type ) const { return _ui32Type < m_vEnclosing.size() ? m_vEnclosing[_ui32Type] : 0; }

		/**
		 * Gets the members of a type.
		 *
		 * \param _ui8Table MX_T_FIELD, MX_T_METHODDEF, MX_T_PROPERTY, or MX_T_EVENT.
		 * \param _ui32Type The TypeDef row.
		 * \return Returns the rows.
		 **/
		std::vector<uint32_t>											Members( uint8_t _ui8Table, uint32_t _ui32Type ) const;

		/**
		 * Gets the parameter rows of a method.
		 *
		 * \param _ui32Method The MethodDef row.
		 * \return Returns the Param rows.
		 **/
		std::vector<uint32_t>											Params( uint32_t _ui32Method ) const;

		/**
		 * Gets the generic parameter names of a type or method.
		 *
		 * \param _ui8Table MX_T_TYPEDEF or MX_T_METHODDEF.
		 * \param _ui32Row The row.
		 * \return Returns the names in order.
		 **/
		std::vector<std::wstring>										GenericParams( uint8_t _ui8Table, uint32_t _ui32Row ) const;

		/**
		 * Describes the kind of a type (class, interface, struct, enum, delegate).
		 *
		 * \param _ui32Type The TypeDef row.
		 * \return Returns the kind.
		 **/
		std::wstring													TypeKind( uint32_t _ui32Type ) const;

		/**
		 * Describes type flags.
		 *
		 * \param _ui32Flags The flags.
		 * \return Returns the attributes (for example "public sealed abstract").
		 **/
		static std::wstring												TypeAttributes( uint32_t _ui32Flags );

		/**
		 * Describes method flags.
		 *
		 * \param _ui16Flags The flags.
		 * \param _ui16ImplFlags The implementation flags.
		 * \return Returns the attributes.
		 **/
		static std::wstring												MethodAttributes( uint16_t _ui16Flags, uint16_t _ui16ImplFlags );

		/**
		 * Describes field flags.
		 *
		 * \param _ui16Flags The flags.
		 * \return Returns the attributes.
		 **/
		static std::wstring												FieldAttributes( uint16_t _ui16Flags );

		/**
		 * Describes CLI header flags.
		 *
		 * \param _ui32Flags The flags.
		 * \return Returns the names.
		 **/
		static std::wstring												HeaderFlags( uint32_t _ui32Flags );

		/**
		 * Gets the decoded custom attributes of a token.
		 *
		 * \param _ui32Token The parent token (0 for all attributes).
		 * \return Returns the attributes.
		 **/
		std::vector<MX_ATTRIBUTE>										Attributes( uint32_t _ui32Token ) const;

		/**
		 * Gets the manifest resources.
		 *
		 * \return Returns the resources.
		 **/
		const std::vector<MX_RESOURCE> &								Resources() const { return m_vResources; }

		/**
		 * Reads the data of an embedded resource.
		 *
		 * \param _sResource The index in Resources().
		 * \param _vData Receives the bytes.
		 * \return Returns true if the data was read.
		 **/
		bool															ResourceData( size_t _sResource, std::vector<uint8_t> &_vData ) const;

		/**
		 * Gets the v-table fix-ups.
		 *
		 * \return Returns the fix-ups.
		 **/
		const std::vector<MX_VTFIXUP> &									VTableFixups() const { return m_vFixups; }

		/**
		 * Gets the public key token of the assembly.
		 *
		 * \return Returns 16 hexadecimal digits, or an empty string.
		 **/
		const std::wstring &											PublicKeyToken() const { return m_wsToken; }

		/**
		 * Gets the public key token of a public key or token blob.
		 *
		 * \param _vKey The key (or an 8-byte token).
		 * \return Returns the token as 16 hexadecimal digits.
		 **/
		static std::wstring												TokenOfKey( const std::vector<uint8_t> &_vKey );

		/**
		 * Determines whether the strong-name signature is all zeros (delay-signed).
		 *
		 * \return Returns true if the signature area is present and empty.
		 **/
		bool															StrongNameEmpty() const { return m_bSnEmpty; }

		/**
		 * Determines whether the file has a ReadyToRun header.
		 *
		 * \return Returns true if precompiled native code is present.
		 **/
		bool															ReadyToRun() const { return m_bR2R; }

		/**
		 * Gets the ReadyToRun header.
		 *
		 * \param _ui16Major Receives the major version.
		 * \param _ui16Minor Receives the minor version.
		 * \param _ui32Flags Receives the flags.
		 * \param _ui32Sections Receives the number of sections.
		 **/
		void															ReadyToRunInfo( uint16_t &_ui16Major, uint16_t &_ui16Minor, uint32_t &_ui32Flags, uint32_t &_ui32Sections ) const {
			_ui16Major = m_ui16R2RMajor;
			_ui16Minor = m_ui16R2RMinor;
			_ui32Flags = m_ui32R2RFlags;
			_ui32Sections = m_ui32R2RSections;
		}

		/**
		 * Gets the assembly identity (name, version, culture, public key token).
		 *
		 * \return Returns the display name, or the module name for a module.
		 **/
		std::wstring													AssemblyName() const;

		/**
		 * Gets the display name of an AssemblyRef row.
		 *
		 * \param _ui32Row The row.
		 * \return Returns the display name.
		 **/
		std::wstring													AssemblyRefName( uint32_t _ui32Row ) const;

		/**
		 * Reads the IL body of a method.
		 *
		 * \param _ui32Method The MethodDef row.
		 * \param _mbBody Receives the body.
		 * \return Returns true if the body was read.
		 **/
		bool															ReadMethodBody( uint32_t _ui32Method, MX_METHOD_BODY &_mbBody ) const;

		/**
		 * Decodes IL.
		 *
		 * \param _mbBody The body.
		 * \param _cContext The generic context.
		 * \return Returns the instructions.
		 **/
		std::vector<MX_INSTRUCTION>										Disassemble( const MX_METHOD_BODY &_mbBody, const MX_CONTEXT &_cContext ) const;

		/**
		 * Gets the local variables of a body as text.
		 *
		 * \param _mbBody The body.
		 * \param _cContext The generic context.
		 * \return Returns one entry per local.
		 **/
		std::vector<std::wstring>										Locals( const MX_METHOD_BODY &_mbBody, const MX_CONTEXT &_cContext ) const;

		/**
		 * Gets the name of an opcode.
		 *
		 * \param _ui16Opcode The opcode (0xFExx for two-byte opcodes).
		 * \return Returns the name, or an empty string for an undefined opcode.
		 **/
		static std::wstring												OpcodeName( uint16_t _ui16Opcode );

		/**
		 * Gets the operand type of an opcode.
		 *
		 * \param _ui16Opcode The opcode.
		 * \return Returns MX_OPERAND (MX_O_INVALID for an undefined opcode).
		 **/
		static uint8_t													OpcodeOperand( uint16_t _ui16Opcode );

		/**
		 * Gets the name of a table.
		 *
		 * \param _ui8Table The table.
		 * \return Returns the name.
		 **/
		static std::wstring												TableName( uint8_t _ui8Table );

		/**
		 * Gets the number of columns of a table.
		 *
		 * \param _ui8Table The table.
		 * \return Returns the number of columns (0 for unknown tables).
		 **/
		static size_t													ColumnCount( uint8_t _ui8Table );

		/**
		 * Gets the name of a column.
		 *
		 * \param _ui8Table The table.
		 * \param _sColumn The column.
		 * \return Returns the name.
		 **/
		static std::wstring												ColumnName( uint8_t _ui8Table, size_t _sColumn );

		/**
		 * Gets the type of a column.
		 *
		 * \param _ui8Table The table.
		 * \param _sColumn The column.
		 * \param _ui8Arg Receives the table (MX_CT_TABLE) or coded index kind (MX_CT_CODED).
		 * \return Returns MX_COLUMN_TYPE.
		 **/
		static uint8_t													ColumnType( uint8_t _ui8Table, size_t _sColumn, uint8_t &_ui8Arg );

		/**
		 * Decodes a coded index into a token.
		 *
		 * \param _ui8Coded The kind (MX_CODED_INDEX).
		 * \param _ui32Value The value.
		 * \return Returns the token, or 0.
		 **/
		static uint32_t													CodedToken( uint8_t _ui8Coded, uint32_t _ui32Value );

		/**
		 * Formats a number in hexadecimal.
		 *
		 * \param _ui64Value The number.
		 * \param _ui32Digits The minimum number of digits.
		 * \return Returns the text with a 0x prefix.
		 **/
		static std::wstring												Hex( uint64_t _ui64Value, uint32_t _ui32Digits );

		/**
		 * Escapes a string for display as a C# literal.
		 *
		 * \param _wsText The string.
		 * \return Returns the quoted literal.
		 **/
		static std::wstring												Literal( const std::wstring &_wsText );


	protected :
		// == Members.
		/** The PE file. */
		const CPeObject *												m_ppoPe = nullptr;
		/** True if a CLI header was found. */
		bool															m_bPresent = false;
		/** True if the tables stream was decoded. */
		bool															m_bTables = false;
		/** The CLI header. */
		MX_CLI_HEADER													m_chHeader;
		/** The metadata. */
		std::vector<uint8_t>											m_vMeta;
		/** The file offset of the metadata root. */
		uint64_t														m_ui64MetaOffset = 0;
		/** The major version of the metadata root. */
		uint16_t														m_ui16MetaMajor = 0;
		/** The minor version of the metadata root. */
		uint16_t														m_ui16MetaMinor = 0;
		/** The version string. */
		std::wstring													m_wsVersion;
		/** The streams. */
		std::vector<MX_STREAM>											m_vStreams;
		/** The major version of the tables stream. */
		uint8_t															m_ui8TablesMajor = 0;
		/** The minor version of the tables stream. */
		uint8_t															m_ui8TablesMinor = 0;
		/** The heap-size flags. */
		uint8_t															m_ui8HeapSizes = 0;
		/** True for an uncompressed tables stream. */
		bool															m_bUncompressed = false;
		/** The tables. */
		MX_TABLE														m_tTables[MX_T_MAX];
		/** The #Strings stream, or SIZE_MAX. */
		size_t															m_sStrings = SIZE_MAX;
		/** The #US stream, or SIZE_MAX. */
		size_t															m_sUs = SIZE_MAX;
		/** The #GUID stream, or SIZE_MAX. */
		size_t															m_sGuid = SIZE_MAX;
		/** The #Blob stream, or SIZE_MAX. */
		size_t															m_sBlob = SIZE_MAX;
		/** The TypeDef that owns each MethodDef row. */
		std::vector<uint32_t>											m_vMethodOwner;
		/** The TypeDef that owns each Field row. */
		std::vector<uint32_t>											m_vFieldOwner;
		/** The enclosing TypeDef of each TypeDef row. */
		std::vector<uint32_t>											m_vEnclosing;
		/** Generic parameters as (owner token, GenericParam row), sorted. */
		std::vector<std::pair<uint32_t, uint32_t>>						m_vGenerics;
		/** The manifest resources. */
		std::vector<MX_RESOURCE>										m_vResources;
		/** The v-table fix-ups. */
		std::vector<MX_VTFIXUP>											m_vFixups;
		/** The findings. */
		std::vector<MX_FINDING>											m_vFindings;
		/** The public key token of the assembly. */
		std::wstring													m_wsToken;
		/** True if the strong-name signature is all zeros. */
		bool															m_bSnEmpty = false;
		/** True if a ReadyToRun header was found. */
		bool															m_bR2R = false;
		/** The major ReadyToRun version. */
		uint16_t														m_ui16R2RMajor = 0;
		/** The minor ReadyToRun version. */
		uint16_t														m_ui16R2RMinor = 0;
		/** The ReadyToRun flags. */
		uint32_t														m_ui32R2RFlags = 0;
		/** The number of ReadyToRun sections. */
		uint32_t														m_ui32R2RSections = 0;


		// == Functions.
		/**
		 * Reads bytes at an RVA.
		 *
		 * \param _ui32Rva The RVA.
		 * \param _pvDst The destination.
		 * \param _ui32Size The number of bytes.
		 * \return Returns true if every byte was read.
		 **/
		bool															ReadRva( uint32_t _ui32Rva, void * _pvDst, uint32_t _ui32Size ) const;

		/**
		 * Decodes the metadata root and the streams.
		 *
		 * \return Returns true if the root is valid.
		 **/
		bool															ParseRoot();

		/**
		 * Decodes the tables stream.
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the tables were decoded.
		 **/
		bool															ParseTables( size_t _sStream );

		/**
		 * Builds the owner and nesting maps.
		 **/
		void															BuildMaps();

		/**
		 * Decodes the manifest resources.
		 **/
		void															ParseResources();

		/**
		 * Decodes the entries of a .resources file.
		 *
		 * \param _vData The file.
		 * \param _rResource Receives the entries.
		 **/
		void															ParseResourcesFile( const std::vector<uint8_t> &_vData, MX_RESOURCE &_rResource ) const;

		/**
		 * Decodes the strong-name signature, the v-table fix-ups, and the ReadyToRun header.
		 **/
		void															ParseExtras();

		/**
		 * Adds a finding.
		 *
		 * \param _ui8Severity The severity.
		 * \param _wsText The description.
		 **/
		void															AddFinding( uint8_t _ui8Severity, const std::wstring &_wsText );

		/**
		 * Gets the size of an index into a table.
		 *
		 * \param _ui8Table The table.
		 * \return Returns 2 or 4.
		 **/
		uint32_t														TableIndexSize( uint8_t _ui8Table ) const;

		/**
		 * Gets the size of a coded index.
		 *
		 * \param _ui8Coded The kind.
		 * \return Returns 2 or 4.
		 **/
		uint32_t														CodedIndexSize( uint8_t _ui8Coded ) const;

		/**
		 * Gets the range of a list column (FieldList, MethodList, ParamList, EventList, PropertyList).
		 *
		 * \param _ui8Owner The owning table.
		 * \param _ui32Row The owning row.
		 * \param _sColumn The list column.
		 * \param _ui8Target The target table.
		 * \return Returns the target rows (resolved through pointer tables).
		 **/
		std::vector<uint32_t>											ListRange( uint8_t _ui8Owner, uint32_t _ui32Row, size_t _sColumn, uint8_t _ui8Target ) const;

		/**
		 * Gets the full name of a TypeRef.
		 *
		 * \param _ui32Row The row.
		 * \param _ui32Depth The recursion depth.
		 * \return Returns the name.
		 **/
		std::wstring													TypeRefName( uint32_t _ui32Row, uint32_t _ui32Depth ) const;

		/**
		 * Decodes a type in a signature.
		 *
		 * \param _pui8Sig The signature.
		 * \param _sSize The size.
		 * \param _sPos The position (updated).
		 * \param _cContext The generic context.
		 * \param _ui32Depth The recursion depth.
		 * \return Returns the type, or an empty string on failure.
		 **/
		std::wstring													SigType( const uint8_t * _pui8Sig, size_t _sSize, size_t &_sPos, const MX_CONTEXT &_cContext, uint32_t _ui32Depth ) const;

		/**
		 * Decodes a method signature.
		 *
		 * \param _vSig The signature.
		 * \param _wsName The method name.
		 * \param _vNames The parameter names (may be empty).
		 * \param _cContext The generic context.
		 * \return Returns the signature as text.
		 **/
		std::wstring													MethodSigText( const std::vector<uint8_t> &_vSig, const std::wstring &_wsName, const std::vector<std::wstring> &_vNames, const MX_CONTEXT &_cContext ) const;

		/**
		 * Gets the parameter types of a method signature.
		 *
		 * \param _vSig The signature.
		 * \param _vTypes Receives the element types (raw bytes of each parameter for attribute decoding).
		 * \param _vNames Receives the type names.
		 * \return Returns true if the signature was decoded.
		 **/
		bool															MethodParams( const std::vector<uint8_t> &_vSig, std::vector<std::vector<uint8_t>> &_vTypes, std::vector<std::wstring> &_vNames ) const;

		/**
		 * Decodes a custom attribute value.
		 *
		 * \param _ui32Ctor The constructor token.
		 * \param _vValue The value blob.
		 * \param _wsText Receives the arguments.
		 * \return Returns true if the value was decoded.
		 **/
		bool															DecodeAttribute( uint32_t _ui32Ctor, const std::vector<uint8_t> &_vValue, std::wstring &_wsText ) const;

		/**
		 * Gets the name and signature blob of a method token.
		 *
		 * \param _ui32Token A MethodDef, MemberRef, or MethodSpec token.
		 * \return Returns a description like "void List<int>::Add(int)".
		 **/
		std::wstring													MethodTokenText( uint32_t _ui32Token ) const;

		/**
		 * Gets a description of a field token.
		 *
		 * \param _ui32Token A Field or MemberRef token.
		 * \return Returns a description like "int Point::X".
		 **/
		std::wstring													FieldTokenText( uint32_t _ui32Token ) const;
	};

}	// namespace mx
