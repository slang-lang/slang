#!/usr/bin/env slang

public object Node {
	public static int destroyed = 0;

	public Node other;
	public int mValue;

	public void Constructor(int value) {
		mValue = value;
	}

	public void Destructor() { Node.destroyed++; }

	// drops the last outside reference while the method is still running
	public int release(Holder holder) modify {
		holder.node = new Node(0);
		createGarbage();

		return mValue;
	}

	private void createGarbage() {
		for ( int i = 0; i < 3000; i++ ) {
			Node a = new Node(i);
			a.other = a;
		}
	}
}

public object Holder {
	public Node node;

	public void Constructor() { }
}

public object Link {
	public Derived owner;

	public void Constructor() { }
}

public object Base {
	protected Link mLink;

	public void Constructor() {
		mLink = new Link();
	}
}

public object Derived extends Base {
	public static int destroyed = 0;

	public void Constructor() {
		base.Constructor();
	}

	public void Destructor() { Derived.destroyed++; }

	// closes a cycle through a member of our base object
	public void close() modify {
		mLink.owner = this;
	}
}

public object Phoenix {
	public static int destroyed = 0;
	public static Phoenix survivor;

	public Phoenix other;
	public int mValue;

	public void Constructor(int value) {
		mValue = value;
	}

	// makes itself reachable again
	public void Destructor() {
		Phoenix.destroyed++;
		Phoenix.survivor = this.other;
	}
}

// uses exceptions while being destroyed
public object Noisy {
	public Noisy other;

	public void Constructor() { }

	public void Destructor() {
		try { throw 99; }
		catch ( int e ) { }
	}
}

private void createNoisy() {
	Noisy n = new Noisy();
	n.other = n;
}

// a collection inside a catch block must not replace the current exception
private void rethrowAfterCollection() throws {
	try { throw 5; }
	catch ( int e ) {
		for ( int i = 0; i < 3000; i++ ) {
			createNoisy();
		}

		throw;
	}
}

private Node createRing() {
	Node first = new Node(1);
	Node second = new Node(2);
	first.other = second;
	second.other = first;

	return first;
}

private void createCycles() {
	Node a = new Node(1);
	Node b = new Node(2);
	a.other = b;
	b.other = a;

	Derived c = new Derived();
	c.close();
}

private void createPhoenix() {
	Phoenix a = new Phoenix(1);
	Phoenix b = new Phoenix(2);
	a.other = b;
	b.other = a;
}

public void Main(int argc = 0, string args = "") {
	// a cycle which is still referenced from outside must survive
	Node ring = createRing();

	createPhoenix();

	for ( int i = 0; i < 2000; i++ ) {
		createCycles();
	}

	// garbage cycles have been collected while running
	assert( Node.destroyed > 1000 );
	assert( Derived.destroyed > 1000 );

	// ... but nothing which is still in use
	assert( ring.mValue == 1 );
	assert( ring.other.mValue == 2 );
	assert( ring.other.other.mValue == 1 );

	// objects which got resurrected by a destructor are still usable
	assert( Phoenix.destroyed == 2 );
	Phoenix survivor = Phoenix.survivor;
	assert( survivor.mValue > 0 );
	assert( survivor.other.mValue > 0 );

	// an object must not be collected while one of its methods is running
	Holder holder = new Holder();
	holder.node = new Node(42);
	holder.node.other = holder.node;
	assert( holder.node.release(holder) == 42 );

	int caught = 0;
	try { rethrowAfterCollection(); }
	catch ( int e ) { caught = e; }
	assert( caught == 5 );
}
