#pragma once

#include "../MXMhsX.h"

#include <EEExpEvalContainer.h>

#include <cstdint>
#include <memory>
#include <string>


namespace mx {

	/**
	 * Class CDisasmIdentifiers
	 * \brief Supplies the values of the names (symbols, registers, and so on) and the memory that disassembler, assembler, and debugger
	 *	expressions use.  See CDisasmExpression.
	 **/
	class CDisasmIdentifiers {
	public :
		virtual ~CDisasmIdentifiers() {}


		// == Functions.
		/**
		 * Gets the value of a name.  Called while an expression is parsed (to learn whether the name is known) and each time it is
		 *	evaluated, so it must have no side effects.
		 *
		 * \param _sName The name (UTF-8).
		 * \param _ui64Value Receives the value.
		 * \return Returns true if the name is known.
		 **/
		virtual bool														ResolveIdentifier( const std::string &_sName, uint64_t &_ui64Value ) const = 0;

		/**
		 * Reads memory for the dereference operators (u8[], u16[], and so on).
		 *
		 * \param _ui64Address The address of the first byte.
		 * \param _pvDst Receives the bytes.
		 * \param _sSize The number of bytes to read.
		 * \return Returns true if every byte was read.
		 **/
		virtual bool														ReadMemory( uint64_t /*_ui64Address*/, void * /*_pvDst*/, size_t /*_sSize*/ ) const { return false; }
	};


	/**
	 * Class CDisasmExpression
	 * \brief An expression of the expression evaluator whose names are resolved by a CDisasmIdentifiers (through the evaluator's
	 *	identifier handler), such as sub_8000+3, X*2+Y, or (A+1)&0xFF.  Used by the Go To box and meant for breakpoint conditions and
	 *	for showing the results of instructions.  Parse once and evaluate as often as needed: names are resolved again on each
	 *	evaluation, so the value follows the registers and symbols.
	 **/
	class CDisasmExpression {
	public :
		CDisasmExpression();
		~CDisasmExpression();

		CDisasmExpression( const CDisasmExpression & ) = delete;

		/**
		 * Copying is not allowed (the evaluator's handlers point to this object).
		 *
		 * \return Not applicable.
		 **/
		CDisasmExpression &													operator = ( const CDisasmExpression & ) = delete;


		// == Functions.
		/**
		 * Parses an expression.
		 *
		 * \param _sExpression The expression (UTF-8).
		 * \param _pdiIdentifiers The source of the values of names, or nullptr.  It must outlive the parsed expression.
		 * \param _bTreatAsHex If true, numbers without a prefix or suffix are hexadecimal.
		 * \return Returns true if the expression was parsed.
		 **/
		bool																Parse( const std::string &_sExpression, const CDisasmIdentifiers * _pdiIdentifiers, bool _bTreatAsHex );

		/**
		 * Evaluates the parsed expression.
		 *
		 * \param _ui64Result Receives the result (as an unsigned integer).
		 * \return Returns true if the expression was parsed and evaluated.
		 **/
		bool																Evaluate( uint64_t &_ui64Result ) const;

		/**
		 * Determines whether an expression has been parsed.
		 *
		 * \return Returns true if an expression has been parsed.
		 **/
		bool																IsParsed() const { return m_upContainer != nullptr; }

		/**
		 * Forgets the expression.
		 **/
		void																Reset();

		/**
		 * Parses and evaluates an expression once.
		 *
		 * \param _sExpression The expression (UTF-8).
		 * \param _pdiIdentifiers The source of the values of names, or nullptr.
		 * \param _bTreatAsHex If true, numbers without a prefix or suffix are hexadecimal.
		 * \param _ui64Result Receives the result.
		 * \return Returns true if the expression was parsed and evaluated.
		 **/
		static bool															Evaluate( const std::string &_sExpression, const CDisasmIdentifiers * _pdiIdentifiers, bool _bTreatAsHex, uint64_t &_ui64Result );


	protected :
		// == Members.
		/** The parsed expression. */
		std::unique_ptr<ee::CExpEvalContainer>								m_upContainer;
		/** The source of the values of names. */
		const CDisasmIdentifiers *											m_pdiIdentifiers = nullptr;


		// == Functions.
		/**
		 * The identifier (and string) handler of the expression evaluator.
		 *
		 * \param _sIdentifier The name.
		 * \param _uiptrData The CDisasmExpression.
		 * \param _peecContainer The container.
		 * \param _rResult Receives the value.
		 * \return Returns true if the name is known.
		 **/
		static bool EE_CALLBACK												IdentifierHandler( const std::string &_sIdentifier, uintptr_t _uiptrData, ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult );

		/**
		 * The address (dereference) handler of the expression evaluator.
		 *
		 * \param _ui64Address The address.
		 * \param _ctType The type to read.
		 * \param _uiptrData The CDisasmExpression.
		 * \param _peecContainer The container.
		 * \param _rResult Receives the value.
		 * \return Returns true if the memory was read.
		 **/
		static bool EE_CALLBACK												AddressHandler( uint64_t _ui64Address, ee::EE_CAST_TYPES _ctType, uintptr_t _uiptrData, ee::CExpEvalContainer * _peecContainer, ee::CExpEvalContainer::EE_RESULT &_rResult );
	};

}	// namespace mx
