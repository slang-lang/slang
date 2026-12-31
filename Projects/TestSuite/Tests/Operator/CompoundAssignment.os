#!/usr/bin/env slang

import System.Integer;

public object Holder {
	public Integer mValue;

	public void Constructor(int value) {
		mValue = new Integer(value);
	}

	public void add(int value) modify {
		mValue += value;
	}
}

// has no assignment operator, so a compound assignment can only replace the reference
public object NoAssignment {
	public int mValue;

	public void Constructor(int value) {
		mValue = value;
	}

	public NoAssignment operator+(int other) const {
		return new NoAssignment(mValue + other);
	}
}

private void AddInt(Integer value ref) {
	value += 2;
}

private void AddObject(Integer value ref) {
	Integer other = new Integer(3);

	value += other;
}

private void Subtract(Integer value ref) {
	value -= 5;
}

private void Multiply(Integer value ref) {
	value *= 4;
}

private void Divide(Integer value ref) {
	value /= 2;
}

public void Main(int argc = 0, string args = "") {
	// changes have to reach the caller
	Integer value = new Integer(10);

	AddInt(value);
	assert( value == 12 );
	AddObject(value);
	assert( value == 15 );
	Subtract(value);
	assert( value == 10 );
	Multiply(value);
	assert( value == 40 );
	Divide(value);
	assert( value == 20 );

	// all references to the same object see the new value
	Integer alias = value;
	alias += 1;
	assert( alias == 21 );
	assert( value == 21 );

	// members
	Holder holder = new Holder(1);
	holder.add(2);
	assert( holder.mValue == 3 );
	holder.mValue += 4;
	assert( holder.mValue == 7 );

	// objects without assignment operator
	NoAssignment first = new NoAssignment(1);
	NoAssignment second = first;
	second += 1;
	assert( first.mValue == 1 );
	assert( second.mValue == 2 );
}
