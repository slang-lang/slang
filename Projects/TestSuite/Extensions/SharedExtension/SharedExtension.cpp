
// Library includes

// Project includes
#include <Core/Designtime/BuildInTypes/Int32Type.h>
#include <Core/Extensions/AExtension.h>
#include <Core/Runtime/BuildInTypes/Int32Type.h>
#include <Core/VirtualMachine/Controller.h>

// Namespace declarations
using namespace Slang;


namespace {


/*
 * looks up an object of the host by its reference
 */
class ReadValue : public Extensions::ExtensionMethod
{
public:
	ReadValue()
	: ExtensionMethod( nullptr, "ReadValue", Designtime::Int32Type::TYPENAME )
	{
		ParameterList params;
		params.push_back( Parameter::CreateDesigntime( "source", Common::TypeDeclaration( _any ) ) );

		setSignature( params );
	}

	Runtime::ControlFlow::E execute( const ParameterList& params, Runtime::Object* result ) override
	{
		ParameterList list = mergeParameters( params );

		auto* source = Controller::Instance().memory()->get( list.front().reference() );
		auto* value = source ? dynamic_cast<Runtime::Object*>( source->resolve( "Value", false, Visibility::Designtime ) ) : nullptr;

		*result = Runtime::Int32Type( value ? value->getValue().toInt() : -1 );

		return Runtime::ControlFlow::Normal;
	}
};

/*
 * creates an object inside of the host, assigning it adds a reference to it
 */
class CreateBox : public Extensions::ExtensionMethod
{
public:
	CreateBox()
	: ExtensionMethod( nullptr, "CreateBox", "Box" )
	{
		setSignature( ParameterList() );
	}

	Runtime::ControlFlow::E execute( const ParameterList& /*params*/, Runtime::Object* result ) override
	{
		*result = *Controller::Instance().repository()->createReference( "Box", ANONYMOUS_OBJECT, PrototypeConstraints(), Repository::InitilizationType::Final );

		return Runtime::ControlFlow::Normal;
	}
};

class SharedExtension : public Extensions::AExtension
{
public:
	SharedExtension()
	: AExtension( "SharedExtension", "0.0.1" )
	{ }

	void initialize( Extensions::ExtensionNamespace* /*space*/ ) override { }

	void provideMethods( Extensions::ExtensionMethods& methods ) override
	{
		methods.push_back( new CreateBox() );
		methods.push_back( new ReadValue() );
	}
};


}


extern "C" Extensions::AExtension* factory() {
	return new SharedExtension();
}
