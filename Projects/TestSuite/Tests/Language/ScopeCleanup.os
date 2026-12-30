#!/usr/bin/env slang

public object Counter {
	public static int destroyed = 0;

	public void Constructor() { }
	public void Destructor() { Counter.destroyed++; }
}

public object Thrower {
	public void Constructor() { }

	public int fail() throws {
		throw 1;
		return 0;
	}
}

private int leaveLoopByReturn() {
	Counter c = new Counter();

	for ( int i = 0; i < 3; i++ ) {
		return i;
	}

	return -1;
}

public void Main(int argc = 0, string args = "") {
	// the loop variable must be gone after leaving the loop early
	for ( int j = 0; j < 3; j++ ) { break; }
	int j = 5;
	assert( j == 5 );

	// locals of the enclosing scopes have to be released
	leaveLoopByReturn();
	assert( Counter.destroyed == 1 );

	// an exception must not leave any scope behind
	try {
		int k = 1;
		int result = (new Thrower()).fail();
	}
	catch ( int e ) { }

	int k = 2;
	assert( k == 2 );
}
