#ifndef Slang_Core_Core_Extensions_AExtension_h
#define Slang_Core_Core_Extensions_AExtension_h


// Library includes
#include <list>
#include <string>
#include <utility>

// Project includes
#include "ExtensionMethod.h"
#include "ExtensionNamespace.h"
#include <Core/VirtualMachine/Controller.h>

// Forward declarations

// Namespace declarations


namespace Slang {

// Forward declarations
class IScope;

namespace Extensions {

class AExtension
{
public:
	explicit AExtension(std::string name, const std::string& version = "")
	: mName(std::move(name))
	, mVersion(version)
	{ }
	virtual ~AExtension() = default;

public:
	virtual void initialize( ExtensionNamespace* space ) = 0;
	virtual void provideMethods( ExtensionMethods& methods ) = 0;

	// Has to be virtual and inline: this way it gets compiled into the extension
	// and changes the extension's view of the controller, not the caller's.
	virtual void attach( Controller& host ) {
		Controller::Attach( host );
	}

public:
	const std::string& getName() const {
		return mName;
	}

	const std::string& getVersion() const {
		return mVersion;
	}

protected:
	std::string mName;
	std::string mVersion;
};

typedef std::list<AExtension*> ExtensionCollection;


}
}


#endif
