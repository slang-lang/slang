
#ifndef Slang_Extensions_System_PutEnv_h
#define Slang_Extensions_System_PutEnv_h


// Library includes
#include <cstdlib>

// Project includes
#include <Core/Designtime/BuildInTypes/StringType.h>
#include <Core/Extensions/ExtensionMethod.h>

// Forward declarations

// Namespace declarations


namespace Slang {
namespace Extensions {
namespace System {


class PutEnv : public ExtensionMethod
{
public:
	PutEnv()
	: ExtensionMethod(0, "putenv", Designtime::Int32Type::TYPENAME)
	{
		ParameterList params;
		params.push_back(Parameter::CreateDesigntime("envvar", Designtime::StringType::TYPENAME));

		setSignature(params);
	}

public:
	Runtime::ControlFlow::E execute( const ParameterList& params, Runtime::Object* result )
	{
		ParameterList list = mergeParameters(params);

		ParameterList::const_iterator it = list.begin();

		std::string param_name = (*it++).value().toStdString();

#ifdef _WIN32
		// copies the provided string
		*result = Runtime::Int32Type(_putenv(param_name.c_str()));
#else
		// putenv keeps a pointer to the provided string, which does not outlive this method, while setenv copies it
		const auto separator = param_name.find('=');
		if ( separator == std::string::npos ) {
			// putenv without '=' removes the variable
			*result = Runtime::Int32Type(unsetenv(param_name.c_str()));
		}
		else {
			*result = Runtime::Int32Type(setenv(param_name.substr(0, separator).c_str(), param_name.substr(separator + 1).c_str(), 1));
		}
#endif

		return Runtime::ControlFlow::Normal;
	}
};


}
}
}


#endif
