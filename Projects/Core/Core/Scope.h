
#ifndef Slang_Core_Core_Scope_h
#define Slang_Core_Core_Scope_h


// Defines
#include <Core/Defines.h>

// Library include
#include <list>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Project includes
#include <Core/Interfaces/IScope.h>
#include <Core/Runtime/Parameter.h>

// Forward declarations

// Namespace declarations


namespace Slang {

// Forward declarations
namespace Common {
	class Method;
}
class Symbol;


class SymbolScope : public IScope
{
public:
	typedef std::map<std::string, Symbol*> Symbols;

public:
	explicit SymbolScope(IScope* parent = nullptr);
	virtual ~SymbolScope() override;

public:	// IScope implementation
	virtual void define(const std::string& name, Symbol* symbol);
	virtual void defineExternal(const std::string& name, Symbol* symbol);
	virtual IScope* getEnclosingScope() const;
	virtual std::string getFullScopeName() const;
	virtual const std::string& getScopeName() const;
	virtual IScope::IType::E getScopeType() const;
	virtual Symbol* resolve(const std::string& name, bool onlyCurrentScope = false, Visibility::E visibility = Visibility::Designtime) const;
	virtual void undefine(const std::string& name);

protected:
	Symbols mExternalSymbols;
	IScope *mParent;
	std::string mScopeName;
	IType::E mScopeType;
	Symbols mSymbols;

private:
	void deinit();
};


class NamedScope : public SymbolScope
{
public:
	explicit NamedScope(const std::string& name, IScope* parent = nullptr);
};


class MethodScope : public IScope
{
public:
	// keeps the methods in the order of their definition, so that they get
	// processed in a predictable order (and not ordered by their address)
	typedef std::list<Common::Method*> MethodCollection;
	typedef std::map<std::string, Symbol*> Symbols;

public:
	explicit MethodScope(std::string name, IScope* parent = nullptr);
	virtual ~MethodScope() override;

public:	// IScope implementation
	virtual void define(const std::string& name, Symbol* symbol);
	virtual void defineExternal(const std::string& name, Symbol* symbol);
	virtual IScope* getEnclosingScope() const;
	virtual std::string getFullScopeName() const;
	virtual const std::string& getScopeName() const;
	virtual IScope::IType::E getScopeType() const;
	virtual Symbol* resolve(const std::string& name, bool onlyCurrentScope = false, Visibility::E visibility = Visibility::Designtime) const;
	virtual void undefine(const std::string& name);

public: // MethodScope implementation
	virtual void defineExternalMethod(const std::string& name, Common::Method* method);
	virtual void defineMethod(const std::string& name, Common::Method* method);
	virtual MethodSymbol* resolveMethod(const std::string& name, const ParameterList& params, bool onlyCurrentScope = false, Visibility::E visibility = Visibility::Designtime) const;
	virtual void undefineMethod(Common::Method* method);

public:
	MethodCollection::const_iterator beginMethods() const;
	MethodCollection::const_iterator endMethods() const;

	Symbols::const_iterator beginSymbols() const;
	Symbols::const_iterator endSymbols() const;

protected:
	virtual void deinit();

	// has to be called after removing from mMethods or mExternalMethods
	void invalidateMethodIndex() { mMethodIndex.index.reset(); }

private:
	// Name index for scopes with many methods, like the global namespace. It is
	// built on the first lookup, so that all other scopes (every object is one)
	// do not pay for it.
	struct MethodsByName {
		std::vector<Common::Method*> own;
		std::vector<Common::Method*> external;
	};
	typedef std::unordered_map<std::string, MethodsByName> MethodIndex;

	// a copy of a scope starts without index and builds its own one
	struct IndexCache {
		std::unique_ptr<MethodIndex> index;

		IndexCache() = default;
		IndexCache(const IndexCache&) { }
		IndexCache& operator=(const IndexCache&) { index.reset(); return *this; }
	};

	static const size_t INDEX_THRESHOLD = 32;

	const MethodIndex& methodIndex() const;

private:
	mutable IndexCache mMethodIndex;

protected:
	Symbols mExternalSymbols;
	MethodCollection mExternalMethods;
	MethodCollection mMethods;
	IScope* mParent;
	std::string mScopeName;
	IType::E mScopeType;
	Symbols mSymbols;
};


}


#endif
