
#ifndef Slang_Core_Core_Common_CallScope_h
#define Slang_Core_Core_Common_CallScope_h


// Library includes

// Project includes
#include <Core/Common/Method.h>
#include <Core/Scope.h>

// Forward declarations

// Namespace declarations


namespace Slang {
namespace Common {

/*
 * The scope of a single method call. It holds "this", the parameters and the
 * locals, while everything else is taken from the method which is executed.
 */
class CallScope : public NamedScope
{
public:
	explicit CallScope(Method* method)
	: NamedScope(method->getScopeName(), method->getEnclosingScope()),
	  mMethod(method)
	{ }

public:
	Method* getMethod() const { return mMethod; }

private:
	Method* mMethod;
};


}
}


#endif
