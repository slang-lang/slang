
#ifndef Slang_Core_Core_VirtualMachine_StackFrame_h
#define Slang_Core_Core_VirtualMachine_StackFrame_h


// Library includes
#include <string>

// Project includes
#include <Core/Common/Token.h>
#include <Core/Runtime/Parameter.h>
#include <Core/Object.h>

// Forward declarations

// Namespace declarations


namespace Slang {

// Forward declarations
class IScope;

class StackFrame
{
public:
	class Scope
	{
	public:
		Scope(IScope* scope, bool allowDelete, bool allowBreakAndContinue);

	public:
		bool mAllowBreakAndContinue;
		bool mAllowDelete;
		IScope* mScope;
	};
	typedef std::list<Scope> Scopes;

public:
	// the frame keeps a reference to params, they have to outlive it
	StackFrame(unsigned long level, IScope* scope, const ParameterList& params);
	~StackFrame();

public:
	bool allowBreakAndContinue() const;

	Runtime::Object& returnValue();

	IScope* getScope() const;
	// the scope this frame has been created with
	IScope* getFrameScope() const { return mScope; }
	void popScope();
	void pushScope(IScope* scope, bool allowDelete, bool allowBreakAndContinue);

	const TokenList& getTokens() const;
	void popTokens();
	void pushTokens(const TokenList& tokens);

	std::string toString() const;

private:
	void operator=( const StackFrame& ) = delete;

private:
	unsigned int mLevel;
	const ParameterList& mParameters;
	Runtime::Object mReturnValue;
	IScope* mScope;
	Scopes mScopeStack;
	TokenStack mTokenStack;
};



}


#endif
