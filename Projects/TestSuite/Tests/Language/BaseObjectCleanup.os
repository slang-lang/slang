#!/usr/bin/env slang

public object Counter {
	public static int destroyed = 0;

	public void Constructor() { }
	public void Destructor() { Counter.destroyed++; }
}

public object Base {
	protected Counter mCounter;

	public void Constructor() {
		mCounter = new Counter();
	}
}

public object Derived extends Base {
	public void Constructor() {
		base.Constructor();
	}
}

private void create() {
	Derived d = new Derived();
}

public void Main(int argc = 0, string args = "") {
	create();

	// the base object (and with it its members) has to be released together with the derived object
	assert( Counter.destroyed == 1 );
}
