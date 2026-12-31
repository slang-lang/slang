
#ifdef _WIN32
#pragma warning(disable : 4127)
#pragma warning(disable : 4702)
#endif

// Header
#include "PrototypeTest.h"

// Library includes

// Project includes
#include <Core/Common/Exceptions.h>
#include <Core/Designtime/Exceptions.h>
#include <Core/VirtualMachine/VirtualMachine.h>

// Extension includes
#ifdef USE_SYSTEM_EXTENSION
#   include <LIBC/Extension.h>
#	include <System/SystemExtension.h>
#endif

// Namespace declarations
using namespace Slang;


namespace Testing {
namespace Prototype {


PrototypeTest::PrototypeTest( const Utils::Common::ILogger* p )
: UnitTest("PrototypeTest"),
  Utils::Common::Logger( p, "PrototypeTest" )
{
}

void PrototypeTest::process()
{
	TEST(testAdvancedPrototypeTest);
	TEST(testBasicPrototypeTest);
	TEST(testBasicPrototypeWithInheritanceConstraint);
	TEST(testBasicPrototypeWithObjectTest);
	TEST(testFail_BasicPrototypeWithInheritanceConstraint);
	TEST(testFail_NestedPrototype);
	TEST(testFail_PrototypeAssignment);
	TEST(testInheritFromPrototypeTest);
	TEST(testPrototypeAsMember);
	TEST(testPrototypeAsParameter);
	TEST(testPrototypeAsPrototypedMember);
	TEST(testPrototypeAsReturnValue);
	TEST(testPrototypeCast);
}

void PrototypeTest::setup()
{
}

void PrototypeTest::teardown()
{
}

void PrototypeTest::testAdvancedPrototypeTest()
{
	try {
		VirtualMachine vm;
#ifdef USE_SYSTEM_EXTENSION
        vm.addExtension(new Extensions::LIBC::Extension());
		vm.addExtension(new Extensions::System::SystemExtension());
#endif
		vm.runScriptFromFile("Tests/Prototypes/AdvancedPrototypeTest.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testBasicPrototypeTest()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/BasicPrototypeTest.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testBasicPrototypeWithInheritanceConstraint()
{
	try {
		VirtualMachine vm;
#ifdef USE_SYSTEM_EXTENSION
        vm.addExtension(new Extensions::LIBC::Extension());
		vm.addExtension(new Extensions::System::SystemExtension());
#endif
		vm.runScriptFromFile("Tests/Prototypes/BasicPrototypeWithInheritanceConstraint.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testBasicPrototypeWithObjectTest()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/BasicPrototypeWithObjectTest.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testFail_BasicPrototypeWithInheritanceConstraint()
{
	try {
		VirtualMachine vm;
#ifdef USE_SYSTEM_EXTENSION
        vm.addExtension(new Extensions::LIBC::Extension());
		vm.addExtension(new Extensions::System::SystemExtension());
#endif
		TTHROWS(vm.runScriptFromFile("Tests/Prototypes/Fail_BasicPrototypeWithInheritanceConstraint.os"), Common::Exceptions::TypeMismatch);
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testFail_NestedPrototype()
{
	try {
		VirtualMachine vm;
		TTHROWS(vm.runScriptFromFile("Tests/Prototypes/Fail_NestedPrototype.os"), Designtime::Exceptions::SyntaxError);

		// automatic success
	}
	catch ( std::exception& e ) {
		// unexpected exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testFail_PrototypeAssignment()
{
	try {
		VirtualMachine vm;
		//TTHROWS(vm.runScriptFromFile("Tests/Prototypes/Fail_PrototypeAssignment.os"), Common::Exceptions::TypeMismatch);
		TTHROWS(vm.runScriptFromFile("Tests/Prototypes/Fail_PrototypeAssignment.os"), Common::Exceptions::TypeMismatch);
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testInheritFromPrototypeTest()
{
	try {
		VirtualMachine vm;
		//TTHROWS(vm.runScriptFromFile("Tests/Prototypes/InheritFromPrototypeTest.os"), Common::Exceptions::NotSupported);
		vm.runScriptFromFile("Tests/Prototypes/InheritFromPrototypeTest.os");
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testPrototypeAsMember()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/PrototypeAsMember.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testPrototypeAsParameter()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/PrototypeAsParameter.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testPrototypeAsPrototypedMember()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/PrototypeAsPrototypedMember.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testPrototypeCast()
{
	try {
		VirtualMachine vm;
#ifdef USE_SYSTEM_EXTENSION
		vm.addExtension(new Slang::Extensions::LIBC::Extension());
		vm.addExtension(new Slang::Extensions::System::SystemExtension());
#endif
		vm.runScriptFromFile("Tests/Prototypes/PrototypeCast.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// unexpected exception has been thrown: test failed!
		TFAIL(e.what());
	}
}

void PrototypeTest::testPrototypeAsReturnValue()
{
	try {
		VirtualMachine vm;
		vm.runScriptFromFile("Tests/Prototypes/PrototypeAsReturnValue.os");

		// automatic success
	}
	catch ( std::exception& e ) {
		// exception has been thrown: test failed!
		TFAIL(e.what());
	}
}


}
}
