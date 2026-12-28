#pragma once

#include "MXLsCode.h"
#include "MXLsCodeValue.h"

#include <cstdint>
#include <vector>

namespace mx {

	/**
	 * Class CLsInterpreter
	 * \brief Runs LS-code: a register file, the temporaries of the running instruction, and memory supplied by an environment.
	 **/
	class CLsInterpreter {
	public :
		// == Enumerations.
		/** How a translation ended (Execute()). */
		enum MX_RESULTS : uint8_t {
			MX_IR_NEXT,																				/**< Execution continues with the next instruction. */
			MX_IR_BRANCH,																			/**< A branch left the instruction. */
			MX_IR_CALL,																				/**< A call. */
			MX_IR_RETURN,																			/**< A return. */
			MX_IR_INTRINSIC,																		/**< An intrinsic the environment did not run. */
			MX_IR_FAULT,																			/**< Memory could not be accessed, a division failed, or an operation was malformed. */
			MX_IR_LIMIT,																			/**< Too many operations ran (a long repeated string operation). */
		};

		/** Limits. */
		enum MX_INTERPRETER_LIMITS : uint32_t {
			MX_IL_MAX_STEPS													= 1U << 22,				/**< The most operations one translation may run. */
		};


		/**
		 * Class CEnvironment
		 * \brief The memory, I/O, and intrinsics an interpreter runs against.
		 **/
		class CEnvironment {
		public :
			virtual ~CEnvironment() {}


			// == Functions.
			/**
			 * Reads memory or I/O.
			 *
			 * \param _ui8Space CLsCode::MX_LS_MEMORY or CLsCode::MX_LS_IO.
			 * \param _ui64Address The address.
			 * \param _pui8Dst Receives the bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns false if the access faults.
			 **/
			virtual bool													Read( uint8_t _ui8Space, uint64_t _ui64Address, uint8_t * _pui8Dst, size_t _sSize ) = 0;

			/**
			 * Writes memory or I/O.
			 *
			 * \param _ui8Space CLsCode::MX_LS_MEMORY or CLsCode::MX_LS_IO.
			 * \param _ui64Address The address.
			 * \param _pui8Src The bytes.
			 * \param _sSize The number of bytes.
			 * \return Returns false if the access faults.
			 **/
			virtual bool													Write( uint8_t _ui8Space, uint64_t _ui64Address, const uint8_t * _pui8Src, size_t _sSize ) = 0;

			/**
			 * Runs an intrinsic.
			 *
			 * \param _oOp The operation.
			 * \param _iInterpreter The interpreter (to read the inputs and write the output).
			 * \return Returns true if the intrinsic ran; false stops the translation with MX_IR_INTRINSIC.
			 **/
			virtual bool													Intrinsic( const CLsCode::MX_OP &/*_oOp*/, CLsInterpreter &/*_iInterpreter*/ ) { return false; }
		};


		CLsInterpreter( const CLsLifter &_llLifter );


		// == Functions.
		/**
		 * Gets the register file.
		 *
		 * \return Returns the bytes of the register space.
		 **/
		std::vector<uint8_t> &												Registers() { return m_vRegs; }

		/**
		 * Gets the register file.
		 *
		 * \return Returns the bytes of the register space.
		 **/
		const std::vector<uint8_t> &										Registers() const { return m_vRegs; }

		/**
		 * Reads a varnode.
		 *
		 * \param _vVar The varnode.
		 * \param _vValue Receives the value.
		 * \return Returns false if the varnode cannot be read.
		 **/
		bool																Get( const CLsCode::MX_VARNODE &_vVar, CLsValue &_vValue );

		/**
		 * Writes a varnode.
		 *
		 * \param _vVar The varnode.
		 * \param _vValue The value.
		 * \return Returns false if the varnode cannot be written.
		 **/
		bool																Set( const CLsCode::MX_VARNODE &_vVar, const CLsValue &_vValue );

		/**
		 * Runs a translation.
		 *
		 * \param _tTranslation The translation.
		 * \param _eEnv The environment.
		 * \param _ui64Next Receives the address execution continues at (for MX_IR_NEXT, MX_IR_BRANCH, MX_IR_CALL, and MX_IR_RETURN).
		 * \param _psStop Receives the index of the operation that stopped the translation, or nullptr.
		 * \return Returns an MX_RESULTS value.
		 **/
		uint8_t																Execute( const CLsCode::MX_TRANSLATION &_tTranslation, CEnvironment &_eEnv, uint64_t &_ui64Next, size_t * _psStop = nullptr );


	protected :
		// == Members.
		/** The lifter. */
		const CLsLifter *													m_pllLifter;
		/** The register file. */
		std::vector<uint8_t>												m_vRegs;
		/** The temporaries. */
		std::vector<uint8_t>												m_vTemps;
		/** The environment of the running translation. */
		CEnvironment *														m_peEnv = nullptr;
	};

}	// namespace mx
