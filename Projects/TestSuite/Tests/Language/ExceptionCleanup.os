#!/usr/bin/env slang

public object Tracked {
	public static int destroyed = 0;

	public int mValue;

	public void Constructor(int value) {
		mValue = value;
	}

	public void Destructor() { Tracked.destroyed++; }
}

// uses exceptions while being destroyed
public object Noisy {
	public void Constructor() { }

	public void Destructor() {
		try { throw 99; }
		catch ( int e ) { }
	}
}

private int fail() throws {
	throw 3;
	return 0;
}

private void throwTracked(int value) throws {
	throw new Tracked(value);
}

public void Main(int argc = 0, string args = "") {
	// an exception object has to be released as soon as it gets replaced
	for ( int i = 0; i < 5; i++ ) {
		try { throwTracked(i); }
		catch ( Tracked e ) { assert( e.mValue == i ); }
	}
	assert( Tracked.destroyed == 4 );

	// an exception thrown while evaluating a throw expression
	try { throw fail(); }
	catch ( int e ) { assert( e == 3 ); }
	assert( Tracked.destroyed == 5 );

	// rethrow keeps the exception object alive
	try {
		try { throwTracked(7); }
		catch ( Tracked e ) { throw; }
	}
	catch ( Tracked e ) { assert( e.mValue == 7 ); }
	assert( Tracked.destroyed == 5 );

	// releasing the previous exception object must not replace the new one
	try { throw new Noisy(); }
	catch ( Noisy e ) { }
	try { throw 5; }
	catch ( int e ) { assert( e == 5 ); }
}
