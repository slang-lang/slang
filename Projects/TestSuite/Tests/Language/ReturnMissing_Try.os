#!/usr/bin/env slang

private int Value(bool value) {
	// without a catch statement all exceptions are swallowed
	try {
		if ( !value ) {
			throw "failed";
		}

		return 1;
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
