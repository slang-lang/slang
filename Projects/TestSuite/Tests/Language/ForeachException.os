#!/usr/bin/env slang

public interface IIterable { }

public object ThrowingIterator {
	private bool mThrowInNext;

	public void Constructor(bool throwInNext) {
		mThrowInNext = throwInNext;
	}

	public bool hasNext() const throws {
		if ( !mThrowInNext ) {
			throw 1;
		}

		return true;
	}

	public int next() modify throws {
		throw 2;
		return 0;
	}
}

public object Collection implements IIterable {
	private bool mThrowInNext;

	public void Constructor(bool throwInNext) {
		mThrowInNext = throwInNext;
	}

	public ThrowingIterator getIterator() const {
		return new ThrowingIterator(mThrowInNext);
	}
}

private void iterate(bool throwInNext) throws {
	Collection c = new Collection(throwInNext);

	foreach ( int x : c ) { }
}

private int catchInSameMethod(bool throwInNext) {
	int result = 0;
	Collection c = new Collection(throwInNext);

	try {
		foreach ( int x : c ) { }
	}
	catch ( int e ) {
		result = e;
	}
	finally {
		result = result + 10;
	}

	return result;
}

public void Main(int argc = 0, string args = "") {
	int value = 7;
	int caught = 0;

	// an exception thrown by 'hasNext' must leave the method cleanly
	try { iterate(false); }
	catch ( int e ) { caught = e; }
	assert( caught == 1 );
	assert( value == 7 );

	// the same for 'next'
	try { iterate(true); }
	catch ( int e ) { caught = e; }
	assert( caught == 2 );
	assert( value == 7 );

	// a surrounding try-block in the same method has to catch it
	assert( catchInSameMethod(false) == 11 );
	assert( catchInSameMethod(true) == 12 );
}
