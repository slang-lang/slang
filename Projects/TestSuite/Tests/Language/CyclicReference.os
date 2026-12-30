#!/usr/bin/env slang

public object Node {
	public Node other;

	public void Constructor() { }
}

public void Main(int argc = 0, string args = "") {
	Node first = new Node();
	Node second = new Node();

	// objects referencing each other must not crash the VM on shutdown
	first.other = second;
	second.other = first;

	// a self referencing object as well
	Node self = new Node();
	self.other = self;
}
