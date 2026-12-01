#pragma once

// GCC knows __cdecl only on 32-bit x86 Windows; elsewhere it means nothing.
#if defined( __GNUC__ ) && !defined( __clang__ ) && !defined( _WIN32 ) && !defined( __cdecl )
#define __cdecl
#endif	// #if defined( __GNUC__ ) && !defined( __clang__ ) && !defined( _WIN32 ) && !defined( __cdecl )

#include "EEExpEval.h"
#include <ctime>


// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
// MACROS
// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
#ifndef yy
#define yy																ee
#endif	// #ifndef yy
#ifdef YYSTYPE
#undef YYSTYPE
#endif	// #ifdef YYSTYPE
#define YYSTYPE															EE_SYNTAX_NODES


namespace ee {

	// == Node types.
	/**
	 * \brief Expression-evaluator node kinds.
	 *
	 * These values identify the type of a node in the compiled syntax tree produced by the parser.
	 * Node types cover literals, identifiers, operators, control flow, container operations (strings/vectors),
	 * numeric helpers (casts, bit reinterpretation, custom float formats), DSP/window functions, integration
	 * helpers, and array construction utilities.
	 *
	 * \note The meaning of node fields (u/v/w/x/y/z/a) depends on the selected node type.
	 */
	enum EE_NODES {
		EE_N_NUMERICCONSTANT,
		EE_N_STRING,
		EE_N_CUSTOM_VAR,
		EE_N_ARRAY,
		EE_N_STRINGARRAY,
		EE_N_STRINGARRAY_EX,
		EE_N_ARRAY_ACCESS,
		EE_N_ARRAY_ACCESS_EX,
		EE_N_POSTFIX_PLUSPLUS,
		EE_N_POSTFIX_MINUSMINUS,
		EE_N_PREFIX_PLUSPLUS,
		EE_N_PREFIX_MINUSMINUS,
		//EE_N_CAST,
		EE_N_ADDRESS,
		EE_N_MEMBERACCESS,
		EE_N_USER_VAR,
		EE_N_NUMBERED_PARM,
		EE_N_DYNAMIC_NUMBERED_PARM,
		EE_N_DYNAMIC_NUMBERED_PARM_EXP,
		EE_N_NUMBERED_PARM_TOTAL,
		EE_N_UNARY,
		EE_N_CAST,
		EE_N_OP,
		EE_N_CONDITIONAL,
		EE_N_INTRINSIC_0,
		EE_N_INTRINSIC_0_SIGNED,
		EE_N_INTRINSIC_0_UNSIGNED_DIVISOR,
		EE_N_INTRINSIC_1,
		EE_N_INTRINSIC_1_FLOAT_FLOAT,
		EE_N_INTRINSIC_1_UNSIGNED_UNSIGNED16,
		EE_N_INTRINSIC_1_UNSIGNED_UNSIGNED32,
		EE_N_INTRINSIC_1_UNSIGNED_UNSIGNED64,
		EE_N_INTRINSIC_1_BOOL_FLOAT,
		EE_N_INTRINSIC_1_INT_FLOAT,
		EE_N_INTRINSIC_2,
		EE_N_INTRINSIC_2_FLOAT_FLOAT_FLOAT,
		EE_N_INTRINSIC_2_FLOAT_FLOAT32_FLOAT32,
		EE_N_INTRINSIC_2_FLOAT_FLOAT80_FLOAT80,
		EE_N_INTRINSIC_2_FLOAT_FLOAT32_FLOAT80,
		EE_N_INTRINSIC_3,
		EE_N_INTRINSIC_3_FLOAT_FLOAT_FLOAT_FLOAT,
		EE_N_INTRINSIC_3_BOOL_FLOAT32_FLOAT32_FLOAT32,
		EE_N_INTRINSIC_3_BOOL_FLOAT_FLOAT_FLOAT,
		EE_N_ASFLOAT,
		EE_N_ASDOUBLE,
		EE_N_ASXFLOAT,
		EE_N_ASXFLOAT_FROM_DOUBLE,
		EE_N_ASFLOAT16,
		EE_N_ASFLOAT14,
		EE_N_ASFLOAT11,
		EE_N_ASFLOAT10,
		EE_N_ASXFLOAT_MAX,
		EE_N_ASXFLOAT_MIN,
		EE_N_ASXFLOAT_TRUE_MIN,
		EE_N_ASXFLOAT_NAN,
		EE_N_ASXFLOAT_INF,
		EE_N_ASXFLOAT_SUBNORM_MAX,
		EE_N_ASXFLOAT_EPS,
		EE_N_ASXFLOAT_SIGNBIT,
		EE_N_ASXFLOAT_EXPBITS,
		EE_N_ASXFLOAT_MANBITS,
		EE_N_COMPOUND_STATEMENT,
		EE_N_WHILE_LOOP,
		EE_N_FOR_LOOP,
		EE_N_DO_WHILE_LOOP,
		EE_N_FOREACHDECL0,
		EE_N_FOREACHDECL1,
		EE_N_FOREACHDECL2,
		EE_N_FOREACH,
		EE_N_FOREACHOBJ,
		EE_N_FOREACHSTR,
		EE_N_IF,
		EE_N_CONTINUE,
		EE_N_BREAK,
		EE_N_ASSIGNMENT,
		EE_N_CREATE_ARRAY,
		EE_N_ARRAY_ASSIGNMENT,
		EE_N_ARRAY_ASSIGNMENT_OBJ,
		EE_N_ADDRESS_ASSIGNMENT,
		EE_N_ARRAY_INITIALIZER,
		EE_N_ARRAY_INITIALIZER_LIST,
		EE_N_ARRAY_CREATE_VECTOR,
		EE_N_ARG_LIST_ENTRY,
		EE_N_ARG_LIST,
		EE_N_FORMAT,
		EE_N_START_VECTOR,
		EE_N_END_VECTOR,
		EE_N_VECTOR_ADD,
		EE_N_VECTOR_SUB,
		EE_N_VECTOR_MUL,
		EE_N_VECTOR_DOT,
		EE_N_VECTOR_CROSS,
		EE_N_VECTOR_APPEND_IDENT,
		EE_N_VECTOR_APPEND,
		EE_N_VECTOR_ASSIGN,
		EE_N_VECTOR_AT_IDENT,
		EE_N_VECTOR_AT,
		EE_N_VECTOR_CAPACITY_IDENT,
		EE_N_VECTOR_CAPACITY,
		EE_N_VECTOR_CLEAR_IDENT,
		EE_N_VECTOR_CLEAR,
		EE_N_VECTOR_EMPTY_IDENT,
		EE_N_VECTOR_EMPTY,
		EE_N_VECTOR_ERASE_IDENT,
		EE_N_VECTOR_ERASE,
		EE_N_VECTOR_INSERT,
		EE_N_VECTOR_MAX_SIZE_IDENT,
		EE_N_VECTOR_MAX_SIZE,
		EE_N_VECTOR_MAG_IDENT,
		EE_N_VECTOR_MAG,
		EE_N_VECTOR_MAG_SQ_IDENT,
		EE_N_VECTOR_MAG_SQ,
		EE_N_VECTOR_NORMALIZE_IDENT,
		EE_N_VECTOR_NORMALIZE,
		EE_N_VECTOR_RESERVE_IDENT,
		EE_N_VECTOR_RESERVE,
		EE_N_VECTOR_RESIZE_IDENT,
		EE_N_VECTOR_RESIZE,
		EE_N_VECTOR_POP_BACK_IDENT,
		EE_N_VECTOR_POP_BACK,
		EE_N_VECTOR_PUSH_BACK_IDENT,
		EE_N_VECTOR_PUSH_BACK,
		EE_N_VECTOR_SHRINK_TO_FIT_IDENT,
		EE_N_VECTOR_SHRINK_TO_FIT,
		EE_N_VECTOR_SIZE_IDENT,
		EE_N_VECTOR_SIZE,
		EE_N_VECTOR_SUM_IDENT,
		EE_N_VECTOR_SUM,
		EE_N_VECTOR_SWAP_IDENT,
		EE_N_VECTOR_SWAP,
		EE_N_STRING_TOKENIZE_IDENT,
		EE_N_STRING_TOKENIZE,

		EE_N_BARTHANN,
		EE_N_BARTLETT,
		EE_N_BLACKMAN,
		EE_N_BLACKMANHARRIS,
		EE_N_BLACKMANNUTTAL,
		EE_N_BOHMAN,
		EE_N_BOXCAR,
		EE_N_CHEBWIN,
		EE_N_COSINE,
		EE_N_EXPONENTIAL,
		EE_N_FLATTOP,
		EE_N_GAUSSIAN,
		EE_N_GENERAL_COSINE,
		EE_N_GENERAL_GAUSSIAN,
		EE_N_GENERAL_HAMMING,
		EE_N_HAMMING,
		EE_N_HANN,
		EE_N_KAISER,
		EE_N_KAISER_BESSEL,
		EE_N_LANCZOS,
		EE_N_NUTTAL,
		EE_N_PARZEN,
		EE_N_TAYLOR,
		EE_N_TRIANG,
		EE_N_TUKEY,

		EE_N_TRAPEZOID_1,
		EE_N_TRAPEZOID_2,
		EE_N_TRAPEZOIDSTRIDED_4,
		EE_N_TRAPEZOIDSTRIDED_5,
		EE_N_CUM_TRAPEZOID_1,
		EE_N_CUM_TRAPEZOID_2,
		EE_N_CUM_TRAPEZOIDSTRIDED_1,
		EE_N_CUM_TRAPEZOIDSTRIDED_2,
		EE_N_SIMPSON_1,
		EE_N_SIMPSON_2,
		EE_N_SIMPSONSTRIDED_4,
		EE_N_SIMPSONSTRIDED_5,
		EE_N_CUM_SIMPSON_1,
		EE_N_CUM_SIMPSON_2,
		EE_N_CUM_SIMPSONSTRIDED_1,
		EE_N_CUM_SIMPSONSTRIDED_2,
		EE_N_ROMB,
		EE_N_ROMBSTRIDED,

		EE_N_ARANGE,
		EE_N_FULL,
		EE_N_FULL_LIKE,
		EE_N_GEOMSPACE,
		EE_N_LINSPACE_2,
		EE_N_LINSPACE_3,
		EE_N_LINSPACE_4,
		EE_N_LOGSPACE,
		EE_N_ONES,
		EE_N_ONES_LIKE,
		EE_N_ZEROS,
		EE_N_ZEROS_LIKE,
	};

	/**
	 * \brief Numeric constant categories used by the evaluator.
	 *
	 * These tags identify the runtime representation stored in an \ref EE_RESULT and define the cast priority
	 * used when combining numeric values. Invalid is reserved to signal failures or non-values.
	 */
	enum EE_NUM_CONSTANTS {
		EE_NC_UNSIGNED													= 0x00,
		EE_NC_SIGNED													= 0x01,
		EE_NC_FLOATING													= 0x02,
		EE_NC_OBJECT													= 0x03,
		EE_NC_INVALID													= 0x80,
		//EE_NC_MASK														= 0xFF,
	};

	/**
	 * \brief Cast targets supported by the expression language.
	 *
	 * These values specify the concrete destination type for explicit casts and address reads/writes.
	 * Floating-point targets include several compact/custom formats in addition to float and double.
	 */
	enum EE_CAST_TYPES {
		EE_CT_INT8,
		EE_CT_UINT8,
		EE_CT_INT16,
		EE_CT_UINT16,
		EE_CT_INT32,
		EE_CT_UINT32,
		EE_CT_INT64,
		EE_CT_UINT64,
		EE_CT_FLOAT,
		EE_CT_FLOAT10,
		EE_CT_FLOAT11,
		EE_CT_FLOAT14,
		EE_CT_FLOAT16,
		EE_CT_DOUBLE,
	};

	// Function pointers.
	typedef ::clock_t (__cdecl * Intrins0Clock)();																/**< Function pointer type for no-argument intrinsics that return a clock tick count. */

	/**
	 * \brief Function pointer type for no-argument intrinsics implemented as a call requiring a divisor/operand.
	 *
	 * The specific meaning of the parameter depends on the intrinsic being invoked.
	 *
	 * \param Operand value supplied by the node.
	 * \return Returns a 64-bit unsigned result.
	 */
	typedef uint64_t (* Intrins0Unsigned)( uint64_t );

	/**
	 * \brief Function pointer type for single-parameter floating intrinsics.
	 *
	 * \param Value Input value (double precision).
	 * \return Returns a double-precision result.
	 */
	typedef double (__cdecl * Intrins1_Float_Float)( double );

	/**
	 * \brief Function pointer type for single-parameter 16-bit unsigned intrinsics.
	 *
	 * \param Value Input value.
	 * \return Returns the transformed 16-bit value.
	 */
	typedef uint16_t (__cdecl * Intrins1_Unsigned16_Unsigned16)( uint16_t );

#if defined( _MSC_VER )
	/**
	 * \brief Function pointer type for single-parameter 32-bit unsigned intrinsics on MSVC.
	 *
	 * MSVC uses unsigned long for some compiler/library intrinsics (e.g. ::_byteswap_ulong()).
	 *
	 * \param Value Input value.
	 * \return Returns the transformed 32-bit value.
	 */
	typedef unsigned long (__cdecl * Intrins1_Unsigned32_Unsigned32)( unsigned long );							// Because of ::_byteswap_ulong().

#elif defined( __APPLE__ )
	/**
	 * \brief Function pointer type for single-parameter 32-bit unsigned intrinsics on Apple platforms.
	 *
	 * \param Value Input value.
	 * \return Returns the transformed 32-bit value.
	 */
	typedef uint32_t (__cdecl * Intrins1_Unsigned32_Unsigned32)( uint32_t );
#endif	// #if defined( _MSC_VER )

	/**
	 * \brief Function pointer type for single-parameter 64-bit unsigned intrinsics.
	 *
	 * \param Value Input value.
	 * \return Returns the transformed 64-bit value.
	 */
	typedef uint64_t (__cdecl * Intrins1_Unsigned64_Unsigned64)( uint64_t );

	/**
	 * \brief Function pointer type for intrinsics returning a boolean from a floating input.
	 *
	 * \param Value Input value (double precision).
	 * \return Returns the boolean intrinsic result.
	 */
	typedef bool (__cdecl * Intrins1_Bool_Float)( double );

	/**
	 * \brief Function pointer type for intrinsics returning a signed integer from a floating input.
	 *
	 * \param Value Input value (double precision).
	 * \return Returns the signed intrinsic result.
	 */
	typedef int (__cdecl * Intrins1_Signed_Float)( double );

	/**
	 * \brief Function pointer type for two-parameter floating intrinsics (double precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \return Returns a double-precision result.
	 */
	typedef double (__cdecl * Intrins2_Float_Float_Float)( double, double );

	/**
	 * \brief Function pointer type for two-parameter floating intrinsics (single precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \return Returns a single-precision result.
	 */
	typedef float (__cdecl * Intrins2_Float_Float32_Float32)( float, float );

	/**
	 * \brief Function pointer type for two-parameter floating intrinsics (extended precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \return Returns a long-double result.
	 */
	typedef long double (__cdecl * Intrins2_Float_Float80_Float80)( long double, long double );

	/**
	 * \brief Function pointer type for mixed-precision two-parameter floating intrinsics.
	 *
	 * \param A First input value (float).
	 * \param B Second input value (long double).
	 * \return Returns a float result.
	 */
	typedef float (__cdecl * Intrins2_Float_Float32_Float80)( float, long double );

	/**
	 * \brief Function pointer type for three-parameter floating intrinsics (double precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \param C Third input value.
	 * \return Returns a double-precision result.
	 */
	typedef double (__cdecl * Intrins3_Float_Float_Float_Float)( double, double, double );

	/**
	 * \brief Function pointer type for three-parameter predicates (single precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \param C Third input value.
	 * \return Returns the boolean predicate result.
	 */
	typedef bool (__cdecl * Intrins3_Bool_Float32_Float32_Float32)( float, float, float );

	/**
	 * \brief Function pointer type for three-parameter predicates (double precision).
	 *
	 * \param A First input value.
	 * \param B Second input value.
	 * \param C Third input value.
	 * \return Returns the boolean predicate result.
	 */
	typedef bool (__cdecl * Intrins3_Bool_Float_Float_Float)( double, double, double );

	/**
	 * \brief Bison/Flex semantic value union used by the parser.
	 *
	 * Holds either a primitive semantic value (string index, operator, backing type) or a fully described node
	 * payload via \ref EE_NODE_DATA. Parser actions populate these fields to build the node stack.
	 */
	union YYSTYPE {
		size_t															sStringIndex;							/**< String index. */
		uint32_t														ui32Unary;								/**< Unary operator. */
		uint32_t														ui32Backing;							/**< Backing type (for creating arrays). */
		struct EE_NODE_DATA {
			EE_NODES													nType;									/**< Type of the node. */
			size_t														sNodeIndex;								/**< Index of the node in the stack of nodes. */
			union {
				uint64_t												ui64Val;								/**< 64-bit unsigned integer value. */
				int64_t													i64Val;									/**< 64-bit signed integer value. */
				double													dVal;									/**< Double value. */
				size_t													sStringIndex;							/**< Index of the string/identifier. */
				size_t													sNodeIndex;								/**< When the index of another node is needed. */
				uint32_t												ui32Intrinsic;							/**< Intrinsic. */
			}															u;
			union {
				EE_NUM_CONSTANTS										ncConstType;							/**< Type of numeric constant. */
				EE_CAST_TYPES											ctCast;									/**< Casting to a type. */
				size_t													sStringIndex;							/**< Index of the string. */
				size_t													sNodeIndex;								/**< Index of a node. */
				uint32_t												ui32Op;									/**< Operator. */
				bool													bIsConst;								/**< Is the user variable const? */
			}															v;
			union {
				size_t													sNodeIndex;								/**< Node index. */
			}															w;
			union {
				size_t													sNodeIndex;								/**< Node index. */
			}															x;
			union {
				size_t													sNodeIndex;								/**< Node index. */
			}															y;
			union {
				size_t													sNodeIndex;								/**< Node index. */
			}															z;
			union {
				size_t													sNodeIndex;								/**< Node index. */
			}															a;
			union {
				Intrins0Clock											pfClock;								/**< ::clock(). */
				Intrins0Unsigned										pfIntrins0Unsigned;						/**< Any no-parameter instrinsic that returns a uint64_t. */
				Intrins1_Float_Float									pfIntrins1Float_Float;					/**< Any single-parameter function that takes a double and gives back a double. */
				Intrins1_Unsigned16_Unsigned16							pfIntrins1Unsigned_Unsigned16;			/**< Any single-paremeter function that takes a uint16_t and returns a uint16_t. */
				Intrins1_Unsigned32_Unsigned32							pfIntrins1Unsigned_Unsigned32;			/**< Any single-paremeter function that takes a uint32_t and returns a uint32_t. */
				Intrins1_Unsigned64_Unsigned64							pfIntrins1Unsigned_Unsigned64;			/**< Any single-paremeter function that takes a uint64_t and returns a uint64_t. */
				Intrins1_Bool_Float										pfIntrins1Bool_Float;					/**< Any single-paremeter function that takes a double and returns a bool. */
				Intrins1_Signed_Float									pfIntrins1Signed_Float;					/**< Any single-paremeter function that takes a double and returns an int. */
				Intrins2_Float_Float_Float								pfIntrins2Float_Float_Float;			/**< Any 2-parameter function that takes all doubles and returns a double. */
				Intrins2_Float_Float32_Float32							pfIntrins2Float32_Float32_Float32;		/**< Any 2-parameter function that takes all floats and returns a float. */
				Intrins2_Float_Float80_Float80							pfIntrins2Float80_Float80_Float80;		/**< Any 2-parameter function that takes all long doubles and returns a long double. */
				Intrins2_Float_Float32_Float80							pfIntrins2Float32_Float32_Float80;		/**< Any 2-parameter function that takes a float and long double and returns a float. */
				Intrins3_Float_Float_Float_Float						pfIntrins3Float_Float_Float_Float;		/**< Any 3-parameter function that takes 3 doubles and returns a double. */
				Intrins3_Bool_Float32_Float32_Float32					pfIntrins3Bool_Float32_Float32_Float32;	/**< Any 3-parameter function that takes 3 doubles and returns a bool. */
				Intrins3_Bool_Float_Float_Float							pfIntrins3Bool_Float_Float_Float;		/**< Any 3-parameter function that takes 3 doubles and returns a bool. */
			}															uFuncPtr;
			
		}																ndData;
	};

}	// namespace ee
