
// Header
#include "Controller.h"

// Library includes
#include <cassert>

// Project includes
#include <Core/Common/Namespace.h>

// Namespace declarations


namespace Slang {


Controller::Controller()
: mGlobalScope(nullptr),
  mMemory(nullptr),
  mPhase(Phase::Startup),
  mRepository(nullptr),
  mThreads(nullptr)
{
}

void Controller::deinit()
{
	assert(mPhase > Phase::Startup);

	// run the destructors of unreferenced cycles while everything is still set up
	mMemory->collectCycles();

	delete mGlobalScope;
	mGlobalScope = nullptr;

	mMemory->deinit();
	mThreads->deinit();
	mRepository->deinit();

	delete mThreads;
	mThreads = nullptr;
	delete mMemory;
	mMemory = nullptr;
	delete mRepository;
	mRepository = nullptr;

	mPhase = Phase::Shutdown;
}

Common::Namespace* Controller::globalScope() const
{
	return mGlobalScope;
}

void Controller::init()
{
	assert(mPhase == Phase::Startup || mPhase == Phase::Shutdown);

	assert(!mGlobalScope);
	mGlobalScope = new Common::Namespace(VALUE_NONE, nullptr);

	mMemory = new Memory();
	mRepository = new Repository();
	mThreads = new Threads();

	mMemory->init();
	mRepository->init();
	mThreads->init();

	mPhase = Phase::Preparation;
}

Memory* Controller::memory() const
{
	return mMemory;
}

Controller::Phase::E Controller::phase() const
{
	return mPhase;
}

void Controller::phase(Controller::Phase::E value)
{
	mPhase = value;
}

Repository* Controller::repository() const
{
	return mRepository;
}

Thread* Controller::thread(ThreadId id) const
{
	return mThreads->getThread(id);
}

Threads* Controller::threads() const
{
	return mThreads;
}


}
