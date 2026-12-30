#!/usr/bin/env slang

public object Node {
	public static int destroyed = 0;

	public Node next;

	public void Constructor() { }
	public void Destructor() { Node.destroyed++; }
}

public object Tree {
	public static string order = "";

	public Tree left;
	public Tree right;
	public string mName;

	public void Constructor(string name) {
		mName = name;
	}

	public void Destructor() { Tree.order = Tree.order + mName; }
}

public object Link {
	public static int destroyed = 0;

	public Link next;
	public bool stop;

	public void Constructor() { }

	// releases the next link while the destructor is still running
	public void Destructor() {
		Link.destroyed++;

		if ( !stop ) {
			Link replacement = new Link();
			replacement.stop = true;
			next = replacement;
		}
	}
}

private void createLinks(int length) {
	Link head = new Link();

	for ( int i = 1; i < length; i++ ) {
		Link link = new Link();
		link.next = head;
		head = link;
	}
}

private void createList(int length) {
	Node head = new Node();

	for ( int i = 1; i < length; i++ ) {
		Node node = new Node();
		node.next = head;
		head = node;
	}
}

private void createTree() {
	Tree root = new Tree("a");
	root.left = new Tree("b");
	root.right = new Tree("e");
	root.left.left = new Tree("c");
	root.left.right = new Tree("d");
}

public void Main(int argc = 0, string args = "") {
	// releasing a long chain must not overflow the stack
	createList(50000);
	assert( Node.destroyed == 50000 );

	// neither must a chain which gets released by the destructors themselves
	createLinks(20000);
	assert( Link.destroyed == 40000 );

	// an object gets destroyed before its members, and one member after the other
	createTree();
	print(Tree.order);
	assert( Tree.order == "abcde" );
}
