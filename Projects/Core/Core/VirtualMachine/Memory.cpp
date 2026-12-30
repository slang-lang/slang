
// Header
#include "Memory.h"

// Library includes
#ifdef _WIN32
#else
#	include <cstdint>
#endif

// Project includes
#include <Core/Common/Exceptions.h>
#include <Core/Object.h>
#include <Core/VirtualMachine/Controller.h>
#include <Core/VirtualMachine/StackFrame.h>
#include <Core/VirtualMachine/Threads.h>
#include <Logger/Logger.h>
#include <Tools/Strings.h>

// Namespace declarations


namespace Slang {


Memory::Memory()
: mNextAddress(1),
  mIsShuttingDown(false),
  mAllocations(0),
  mDeferred(nullptr),
  mDeleteDepth(0),
  mIsCollecting(false),
  mReleased(nullptr),
  mThreshold(MIN_THRESHOLD)
{
}

Memory::~Memory()
{
	deinit();
}

void Memory::add(const Runtime::Reference& ref)
{
	// This check has to come first and must not access any member: extensions
	// contain their own copy of the core whose memory is not initialized, so
	// they call this with a null "this" and an invalid reference.
	if ( !ref.isValid() ) {
		// cannot add address 0
		return;
	}
	if ( mIsShuttingDown ) {
		return;
	}

	auto it = mMemory.find(ref);
	if ( it == mMemory.end() ) {
		throw Common::Exceptions::Exception("invalid access for address " + Utils::Tools::toString(ref.getAddress()));
	}

	it->second.mCount++;
}

void Memory::collectCycles()
{
	// Do not collect while an object is being deleted, its members are in an
	// intermediate state then.
	if ( mIsShuttingDown || mIsCollecting || mDeleteDepth > 0 ) {
		return;
	}

	mIsCollecting = true;
	mAllocations = 0;

	ReferenceSet garbage = findGarbage(ReferenceSet());
	if ( !garbage.empty() ) {
		// pin all garbage objects, so that the destructors cannot delete one of them
		for ( const auto& ref : garbage ) {
			mMemory[ref].mCount++;
		}

		// the destructors must not replace the exceptions which are currently in use
		std::map<Thread*, Runtime::ExceptionData> exceptions;
		for ( auto* thread : Controller::Instance().threads()->getThreads() ) {
			exceptions.insert(std::make_pair(thread, thread->exception()));
		}

		// execute the destructors while all objects are still intact
		for ( const auto& ref : garbage ) {
			if ( !mDestructed.insert(ref).second ) {
				continue;
			}

			try {
				mMemory[ref].mObject->Destructor();
			}
			catch ( ... ) {
				OSerror("exception in destructor of '" + mMemory[ref].mObject->QualifiedTypename() + "' during cycle collection");
			}
		}

		for ( const auto& exception : exceptions ) {
			exception.first->exception(exception.second);
		}
		exceptions.clear();

		// a destructor might have made some objects reachable again
		mDying = findGarbage(garbage);

		for ( const auto& ref : garbage ) {
			if ( mDying.find(ref) == mDying.end() ) {
				mMemory[ref].mCount--;
			}
		}

		for ( const auto& ref : mDying ) {
			delete mMemory[ref].mObject;
			mMemory[ref].mObject = nullptr;
		}

		for ( const auto& ref : mDying ) {
			mMemory.erase(ref);
			mDestructed.erase(ref);
		}

		mDying.clear();
	}

	// wait longer the more objects are alive, to keep the overhead constant
	mThreshold = mMemory.size() > MIN_THRESHOLD ? mMemory.size() : MIN_THRESHOLD;
	mIsCollecting = false;
}

/*
 * returns all objects which are only referenced by other garbage objects
 */
Memory::ReferenceSet Memory::findGarbage(const ReferenceSet& pinned) const
{
	std::map<Runtime::Reference, std::vector<Runtime::Reference>> members;
	std::map<Runtime::Reference, unsigned int> internal;
	std::map<const Runtime::Object*, Runtime::Reference> owners;

	// collect the references between all objects
	for ( const auto& entry : mMemory ) {
		if ( !entry.second.mObject ) {
			continue;
		}

		std::vector<const Runtime::Object*> owned;
		entry.second.mObject->collectReferences(members[entry.first], owned);

		for ( const auto* object : owned ) {
			owners[object] = entry.first;
		}
		for ( const auto& ref : members[entry.first] ) {
			internal[ref]++;
		}
	}

	std::vector<Runtime::Reference> reachable;

	// objects which are referenced from outside of the heap are alive ...
	for ( const auto& entry : mMemory ) {
		unsigned int count = entry.second.mCount;
		bool isPinned = pinned.find(entry.first) != pinned.end();
		if ( isPinned ) {
			count--;
		}

		auto it = internal.find(entry.first);
		unsigned int references = it != internal.end() ? it->second : 0;

		// a count of 0 means that the object is still under construction
		if ( count > references || (count == 0 && !isPinned) ) {
			reachable.push_back(entry.first);
		}
	}

	// ... as well as the objects of all currently running methods ...
	for ( const auto* thread : Controller::Instance().threads()->getThreads() ) {
		for ( size_t idx = 0; idx < thread->getNumFrames(); ++idx ) {
			IScope* scope = thread->frame(idx)->getFrameScope();
			Symbol* self = scope ? scope->resolve(IDENTIFIER_THIS, true, Visibility::Designtime) : nullptr;

			auto it = owners.find(dynamic_cast<Runtime::Object*>(self));
			if ( it != owners.end() ) {
				reachable.push_back(it->second);
			}
		}
	}

	// ... and everything which can be reached from them
	ReferenceSet alive;
	while ( !reachable.empty() ) {
		Runtime::Reference ref = reachable.back();
		reachable.pop_back();

		if ( !alive.insert(ref).second ) {
			continue;
		}

		auto it = members.find(ref);
		if ( it != members.end() ) {
			reachable.insert(reachable.end(), it->second.begin(), it->second.end());
		}
	}

	ReferenceSet garbage;
	for ( const auto& entry : mMemory ) {
		if ( entry.second.mObject && alive.find(entry.first) == alive.end() ) {
			garbage.insert(entry.first);
		}
	}

	return garbage;
}

void Memory::deinit()
{
	// Every object gets deleted here, so reference counting has to stop: otherwise
	// the destructor of one object could delete others (or, in case of a reference
	// cycle, itself) a second time while we are iterating over them.
	mIsShuttingDown = true;

	for ( auto& it : mMemory ) {
		/*
		if( it.second.mObject ) {
			std::cout << "Address " << it.first.getAddress() << " is referenced " << it.second.mCount << " time(s)." << std::endl;
		}
		*/

		//it.second.mObject->Destructor();

		// force delete
		delete it.second.mObject;
	}

	mMemory.clear();
}

void Memory::deleteObject(const Runtime::Reference& ref)
{
	// We are releasing the members of another object right now. Deleting them
	// recursively would overflow the stack for long object chains, so we only
	// remember them here.
	if ( mReleased ) {
		mReleased->push_back(ref);
		return;
	}

	// A destructor can release further objects, which deletes them while it is
	// still running. That is a recursion as well, so beyond a certain depth these
	// objects have to wait until the running destructor is done.
	if ( mDeferred && mDeleteDepth >= MAX_DELETE_DEPTH ) {
		mDeferred->push_back(ref);
		return;
	}

	ReferenceList pending{ ref };

	// a destructor might throw, so restore the previous list in any case
	struct DeferredGuard {
		ReferenceList*& mList;
		ReferenceList* mPrevious;
		~DeferredGuard() { mList = mPrevious; }
	} guard{ mDeferred, mDeferred };
	mDeferred = &pending;

	while ( !pending.empty() ) {
		const Runtime::Reference current = pending.front();
		pending.pop_front();

		auto it = mMemory.find(current);
		if ( it == mMemory.end() ) {
			throw Common::Exceptions::Exception("invalid delete for address " + Utils::Tools::toString(current.getAddress()));
		}

		// delete it if it's valid ...
		if ( it->second.mObject ) {
			struct DepthGuard {
				unsigned int& mDepth;
				explicit DepthGuard(unsigned int& depth) : mDepth(depth) { mDepth++; }
				~DepthGuard() { mDepth--; }
			} depth(mDeleteDepth);

			// the cycle collector might have executed the destructor already
			if ( mDestructed.erase(current) == 0 ) {
				it->second.mObject->Destructor();
			}

			ReferenceList released;
			mReleased = &released;
			delete it->second.mObject;
			mReleased = nullptr;

			// the members come next, to keep the order of a recursive deletion
			pending.splice(pending.begin(), released);
		}

		// ... and remove the address from memory
		mMemory.erase(it);
	}
}

Runtime::Object* Memory::get(const Runtime::Reference& ref) const
{
	auto it = mMemory.find(ref);
	if ( it != mMemory.end() ) {
		return it->second.mObject;
	}

	return nullptr;
}

void Memory::init()
{
	mIsShuttingDown = false;
}

const Runtime::Reference& Memory::newObject(Runtime::Object* obj)
{
	const Runtime::Reference& ref = reserveAddress();

	mMemory[ref].mCount = 0;
	mMemory[ref].mObject = obj;
	mAllocations++;

	obj->setReference(ref);

	return ref;
}

void Memory::remove(const Runtime::Reference& ref)
{
	// This check has to come first and must not access any member: extensions
	// contain their own copy of the core whose memory is not initialized, so
	// they call this with a null "this" and an invalid reference.
	if ( !ref.isValid() ) {
		// cannot delete address 0
		return;
	}
	if ( mIsShuttingDown ) {
		return;
	}

	// this object gets deleted by the cycle collector anyway
	if ( mDying.find(ref) != mDying.end() ) {
		return;
	}

	auto it = mMemory.find(ref);
	if ( it == mMemory.end() ) {
		throw Common::Exceptions::Exception("invalid access for address " + Utils::Tools::toString(ref.getAddress()));
	}

	it->second.mCount--;
	if ( it->second.mCount == 0 && it->second.mObject ) {
		deleteObject( it->first );
	}
}

const Runtime::Reference& Memory::reserveAddress()
{
	// 1) the simple way:
	//    only use an address once, so that no address can get
	//    reused and we accidentally make a forgotten reference
	//    valid again although its object has been deleted
	//    long ago;
	if ( mNextAddress >= static_cast<unsigned int>( -1 ) ) {
		// 2) the more sophisticated way:
		//    as soon as we run out of fresh addresses reuse
		//    one that's not actually referencing a valid object
		//    (that means any reference that is NOT in our memory,
		//    a good guess would be to pick the oldest [=lowest]
		//    address again);
		//TODO: implement me

		throw Common::Exceptions::Exception("memory exhausted!");
	}

	// reserve address by creating a new reference
	// and inserting it into our memory
	Runtime::Reference ref(mNextAddress++);
	mMemory[ref] = RefCount();

	return mMemory.rbegin()->first;
}


}
