
#ifdef _WIN32
#pragma warning(disable : 4127)
#pragma warning(disable : 4702)
#endif

// Header
#include "ExtensionsTest.h"

// Library includes

// Project includes
#include <Core/Common/Exceptions.h>
#include <Core/VirtualMachine/VirtualMachine.h>

// Extension includes
#ifdef USE_SYSTEM_EXTENSION
#	include <LIBC/Extension.h>
#	include <System/SystemExtension.h>
#endif

// Namespace declarations
using namespace Slang;


namespace Testing {
namespace Extensions {


ExtensionsTest::ExtensionsTest( const ::Utils::Common::ILogger* p )
: UnitTest( "ExtensionsTest" ),
  Utils::Common::Logger( p, "ExtensionsTest" )
{
}

void ExtensionsTest::process()
{
#ifdef USE_SYSTEM_EXTENSION
	TEST(testPutEnv);
#endif
/*
	TEST(testBasicExpressionParsing);
	TEST(testDataTypeBool);
	TEST(testDataTypeDouble);
	TEST(testDataTypeFloat);
	TEST(testDataTypeInt);
	TEST(testSimpleExtensions);
	TEST(testUnaryMinus);
*/
}

void ExtensionsTest::setup()
{
}

void ExtensionsTest::teardown()
{
}

void ExtensionsTest::testPutEnv()
{
	try {
		VirtualMachine vm;
#ifdef USE_SYSTEM_EXTENSION
		vm.addExtension(new Slang::Extensions::LIBC::Extension());
		vm.addExtension(new Slang::Extensions::System::SystemExtension());
#endif
		vm.runScriptFromFile("Tests/Extensions/System/PutEnv.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// unexpected exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

/*
void ExtensionsTest::testBasicExpressionParsing()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/BasicTest.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void ExtensionsTest::testDataTypeBool()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/DataTypeBool.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void ExtensionsTest::testDataTypeDouble()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/DataTypeDouble.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void ExtensionsTest::testDataTypeFloat()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/DataTypeFloat.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void ExtensionsTest::testDataTypeInt()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/DataTypeInt.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void ExtensionsTest::testSimpleExtensions()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/SimpleExtensions.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed
		TFAIL(e.what());
	}
}

void ExtensionsTest::testUnaryMinus()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Extensions/UnaryMinus.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed
		TFAIL(e.what());
	}
}
*/


}
}
