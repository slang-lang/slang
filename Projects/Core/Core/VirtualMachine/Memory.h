
#ifndef Slang_Core_Core_VirtualMachine_Memory_h
#define Slang_Core_Core_VirtualMachine_Memory_h


// Library includes
#include <cstddef>
#include <list>
#include <map>
#include <set>
#include <vector>

// Project includes
#include <Core/Runtime/Reference.h>
#include <Core/Runtime/Types.h>

// Forward declarations

// Namespace declarations


namespace Slang {

// Forward declarations
namespace Runtime {
	class Object;
}


class Memory
{
public:
	Memory();
	~Memory();

public:
	void deinit();
	void init();

public:
	Runtime::Object* get(const Runtime::Reference& ref) const;
	const Runtime::Reference& newObject(Runtime::Object* obj);

	void add(const Runtime::Reference& ref);
	void remove(const Runtime::Reference& ref);

public:	// Cycle collection
	// Reference counting cannot free objects which reference each other. These
	// get freed by the cycle collector, together with everything they own.
	void collectCycles();
	bool isCycleCollectionDue() const { return mAllocations >= mThreshold; }

private:
	class RefCount
	{
	public:
		explicit RefCount(Runtime::Object* object = nullptr)
		: mCount(0),
		  mObject(object)
		{ }

	public:
		unsigned int mCount;
		Runtime::Object* mObject;
	};

	typedef std::map<Runtime::Reference, RefCount> MemoryMap;
	typedef std::set<Runtime::Reference> ReferenceSet;
	typedef std::list<Runtime::Reference> ReferenceList;

	static const size_t MIN_THRESHOLD = 1000;
	static const unsigned int MAX_DELETE_DEPTH = 100;

private:
	Memory( Memory const& ) = delete;
	void operator=( Memory const& ) = delete;

private:
	void deleteObject(const Runtime::Reference& ref);
	ReferenceSet findGarbage(const ReferenceSet& pinned) const;
	const Runtime::Reference& reserveAddress();

private:
	MemoryMap mMemory;
	Runtime::MemoryId mNextAddress;
	bool mIsShuttingDown;

	// cycle collection
	size_t mAllocations;		// objects created since the last collection
	ReferenceList* mDeferred;	// objects which the innermost deletion still has to process
	unsigned int mDeleteDepth;	// number of objects which are currently being deleted
	ReferenceSet mDestructed;	// destructor already executed by the collector
	ReferenceSet mDying;		// objects which are being deleted by the collector
	bool mIsCollecting;
	ReferenceList* mReleased;	// set while the members of an object get released
	size_t mThreshold;			// number of allocations which triggers a collection
};


}


#endif
