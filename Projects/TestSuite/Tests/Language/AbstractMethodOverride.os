#!/usr/bin/env slang

public abstract object A {
	public abstract void foo();
	public void Constructor() {}
}
public abstract object B extends A {
	public void Constructor() { base.Constructor(); }
}
public object C extends B {
	public void Constructor() { base.Constructor(); }
	public void foo() { print("foo"); }
}
public void Main(int argc = 0, string args = "") {
	for ( int i = 0; i < 3; i++ ) {
		C c = new C();
		c.foo();
	}
	print("done");
}
