
// Header
#include "TreeGenerator.h"

// Library includes
#include <climits>

// Project includes
#include <Core/Common/Exceptions.h>
#include <Core/Common/Method.h>
#include <Core/Common/Namespace.h>
#include <Core/Common/Utils.h>
#include <Core/Designtime/BuildInTypes/VoidType.h>
#include <Core/Designtime/Exceptions.h>
#include <Core/Designtime/Parser/Parser.h>
#include <Core/VirtualMachine/Repository.h>
#include <Core/VirtualMachine/StackFrame.h>
#include <Logger/Logger.h>
#include <Tools/Strings.h>
#include <Utils.h>

// AST includes
#include "Statement.h"

// Namespace declarations


namespace Slang {
namespace AST {


TreeGenerator::TreeGenerator(Repository* repository, bool collectErrors)
: mCollectErrors(collectErrors),
  mErrorCount(0),
  mAllowConstModify(false),
  mControlFlow(Runtime::ControlFlow::Normal),
  mMethod(nullptr),
  mThis(nullptr),
  mRepository( repository ),
  mStackFrame(nullptr)
{
}

/*
 * collects all tokens of a given scope (excluding the surrounding curly brackets)
 */
void TreeGenerator::collectScopeTokens(TokenIterator& token, TokenList& tokens) const
{
	expect(Token::Type::BRACKET_CURLY_OPEN, token);

	// find next balanced '{' & '}' pair
	auto bodyEnd = --findNextBalancedCurlyBracket(token, getTokens().end(), 0, Token::Type::BRACKET_CURLY_CLOSE);

	while ( token != bodyEnd ) {
		tokens.emplace_back((*++token));
	}

	++token;
	expect(Token::Type::BRACKET_CURLY_CLOSE, token);
}

/*
 * determines how the execution of the given node can end
 */
TreeGenerator::Completion TreeGenerator::analyseCompletion(const Node* node) const
{
	const auto* statement = dynamic_cast<const Statement*>(node);
	if ( statement == nullptr ) {
		// empty statement or expression
		return Completion(true);
	}

	switch ( statement->getStatementType() ) {
		case Statement::StatementType::BreakStatement:
			return Completion(false, true);
		case Statement::StatementType::ContinueStatement:
			return Completion(false, false, true);
		case Statement::StatementType::ExitStatement:
		case Statement::StatementType::ReturnStatement:
		case Statement::StatementType::ThrowStatement:
			return Completion();
		case Statement::StatementType::ForStatement: {
			const auto* loop = dynamic_cast<const ForStatement*>(statement);

			return analyseLoop(loop->mCondition, loop->mStatement);
		}
		case Statement::StatementType::IfStatement: {
			const auto* branch = dynamic_cast<const IfStatement*>(statement);

			auto result = analyseCompletion(branch->mIfBlock);
			result.merge(analyseCompletion(branch->mElseBlock));
			return result;
		}
		case Statement::StatementType::Statements:
			return analyseStatements(dynamic_cast<const Statements*>(statement));
		case Statement::StatementType::SwitchStatement:
			return analyseSwitch(dynamic_cast<const SwitchStatement*>(statement));
		case Statement::StatementType::TryStatement:
			return analyseTry(dynamic_cast<const TryStatement*>(statement));
		case Statement::StatementType::WhileStatement: {
			const auto* loop = dynamic_cast<const WhileStatement*>(statement);

			return analyseLoop(loop->mCondition, loop->mStatement);
		}
		default:
			// this includes foreach, because its collection can be empty
			return Completion(true);
	}
}

/*
 * a loop without condition or with a literal 'true' as condition can only be left by a break statement
 */
TreeGenerator::Completion TreeGenerator::analyseLoop(const Node* condition, const Node* body) const
{
	const auto* literal = dynamic_cast<const BooleanLiteralExpression*>(condition);
	const bool isEndless = condition == nullptr || (literal != nullptr && literal->mValue.toBool());

	return Completion(!isEndless || analyseCompletion(body).mBreak);
}

TreeGenerator::Completion TreeGenerator::analyseStatements(const Statements* statements) const
{
	Completion result(true);

	if ( statements != nullptr ) {
		for ( const auto* node : statements->mNodes ) {
			if ( !result.mNormal ) {
				// the remaining statements are unreachable
				break;
			}

			result.mNormal = false;
			result.merge(analyseCompletion(node));
		}
	}

	return result;
}

/*
 * break leaves the switch, continue evaluates it again, so neither of them affects a surrounding loop
 */
TreeGenerator::Completion TreeGenerator::analyseSwitch(const SwitchStatement* statement) const
{
	Completion result;

	for ( const auto* caseStatement : statement->mCaseStatements ) {
		result.merge(analyseStatements(caseStatement->mCaseBlock));
	}

	if ( statement->mDefaultStatement != nullptr || !coversAllEnumValues(statement) ) {
		result.merge(analyseStatements(statement->mDefaultStatement));
	}

	return Completion(result.mNormal || result.mBreak);
}

TreeGenerator::Completion TreeGenerator::analyseTry(const TryStatement* statement) const
{
	auto result = analyseStatements(statement->mTryBlock);

	if ( statement->mCatchStatements.empty() ) {
		// a try-block without catch statements swallows all exceptions and continues after it
		result.mNormal = true;
	}

	for ( const auto* catchStatement : statement->mCatchStatements ) {
		result.merge(analyseStatements(catchStatement->mStatements));
	}

	// control flow changes in a finally-block replace those of the try- and catch-blocks
	auto finallyResult = analyseStatements(statement->mFinallyBlock);
	if ( finallyResult.mNormal ) {
		finallyResult.mNormal = false;
		finallyResult.merge(result);
	}

	return finallyResult;
}

bool TreeGenerator::coversAllEnumValues(const SwitchStatement* statement) const
{
	const auto* expression = dynamic_cast<const Expression*>(statement->mExpression);
	if ( expression == nullptr ) {
		return false;
	}

	const Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(expression->getResultType());
	if ( blueprint == nullptr || !blueprint->isEnumeration() ) {
		return false;
	}

	std::set<std::string> values;
	for ( const auto* caseStatement : statement->mCaseStatements ) {
		const auto* symbol = dynamic_cast<const SymbolExpression*>(caseStatement->mCaseExpression);
		if ( symbol != nullptr ) {
			values.insert(symbol->innerName());
		}
	}

	for ( auto it = blueprint->beginSymbols(); it != blueprint->endSymbols(); ++it ) {
		if ( values.find(it->first) == values.end() ) {
			return false;
		}
	}

	return true;
}

Node* TreeGenerator::expression(TokenIterator& start)
{
	auto* expression = parseCondition(start);

	for ( ; ; ) {
		const Token::Type::E op = start->type();
		if ( op != Token::Type::AND &&
			 op != Token::Type::NAND &&
			 op != Token::Type::NOR &&
			 op != Token::Type::OR ) {
			return expression;
		}

		const Token operation = (*start);
		Node* right = parseCondition(++start);
		/*std::string type = resolveType(start, expression, operation, right);*/

		expression = new BooleanBinaryExpression(expression, operation, right);
	}
}

void TreeGenerator::finalize(const Statements* statements)
{
	if ( !mThrownExceptions.empty() && !mMethod->throws() ) {
		// this method is not marked as 'throwing', but it throws uncaught exceptions
		std::string exceptions = "'";
		for ( auto it = mThrownExceptions.cbegin(); it != mThrownExceptions.cend(); ++it ) {
			if ( it != mThrownExceptions.cbegin() ) {
				exceptions += "', '";
			}
			exceptions += (*it);
		}
		exceptions += "'";

		throw Common::Exceptions::ControlFlowException("'" + mMethod->getFullScopeName() + "' throws " + exceptions + " exception(s) although it is not marked with 'throws'");
	}

	// verify that the end of a non-void method cannot be reached without a return statement
	if ( mMethod->QualifiedTypename() != Designtime::VoidType::TYPENAME && analyseStatements(statements).mNormal ) {
		Token last;
		if ( !mMethod->getTokens().empty() ) {
			last = mMethod->getTokens().back();
		}

		throw Designtime::Exceptions::SyntaxError("return statement missing on at least one path through '" + mMethod->getFullScopeName() + "'", last.position());
	}

	// pop tokens;
	mStackFrame->popTokens();
	// pop scope
	mStackFrame->popScope();
	// delete stack frame
	delete mStackFrame;
	mStackFrame = nullptr;

	// reset reusable members
	mThis = nullptr;
	mMethod = nullptr;
	mControlFlow = Runtime::ControlFlow::Normal;
	mAllowConstModify = false;
}

/*
 * executes the given tokens in a separate scope
 */
Statements* TreeGenerator::generate(const TokenList& tokens, bool allowBreakAndContinue, bool needsControlStatement)
{
	// reset control flow to be able to check for missing control flow statements during switch/case
	mControlFlow = Runtime::ControlFlow::Normal;

	Statements* statements{ nullptr };

	pushScope(nullptr, allowBreakAndContinue);
		pushTokens(tokens);
			auto start = getTokens().begin();
			auto end   = getTokens().end();

			const Common::Position position(start != end ? start->position() : Common::Position());

			statements = process(start, end);

			if ( needsControlStatement && mControlFlow == Runtime::ControlFlow::Normal ) {
				throw Common::Exceptions::ControlFlowException("block is missing control flow statement", position);
			}
		popTokens();
	popScope();

	return statements;
}

/*
 * generates the abstract syntax tree that is executed by the TreeInterpreter for the given method
 */
Statements* TreeGenerator::generateAST(const Common::Method* method)
{
	Common::Method scope(*method);

	initialize(&scope);

	// generate AST
	Statements* statements = generate(method->getTokens());

	finalize(statements);

	return statements;
}

MethodScope* TreeGenerator::getEnclosingMethodScope(const IScope* scope)
{
	while ( scope ) {
		auto* methodScope = dynamic_cast<MethodScope*>(scope->getEnclosingScope());
		if ( methodScope ) {
			return methodScope;
		}

		scope = scope->getEnclosingScope();
	}

	return nullptr;
}

MethodScope* TreeGenerator::getMethodScope(IScope* scope)
{
	auto* result = dynamic_cast<MethodScope*>(scope);

	return result ? result : getEnclosingMethodScope(scope);
}

IScope* TreeGenerator::getScope() const
{
	return mStackFrame->getScope();
}

const TokenList& TreeGenerator::getTokens() const
{
	return mStackFrame->getTokens();
}

/*
 * returns the number of errors that occurred during AST generation
 */
size_t TreeGenerator::hasErrors() const
{
	return mErrorCount;
}

void TreeGenerator::initialize(Common::Method* method)
{
	// initialize reusable members
	mAllowConstModify = method->getMethodType() == MethodType::Constructor || method->getMethodType() == MethodType::Destructor;
	mControlFlow = Runtime::ControlFlow::Normal;
	mMethod = method;
	mThis = dynamic_cast<Designtime::BluePrintObject*>(method->getEnclosingScope());
	mThrownExceptions.clear();

	// create new stack frame
	mStackFrame = new StackFrame(0, mMethod, mMethod->provideSignature());
	// push scope
	mStackFrame->pushScope(mMethod, false, false);
	// push tokens
	mStackFrame->pushTokens(mMethod->getTokens());

	IScope* scope = getScope();

	// add 'this' symbol to method
	if ( mThis && !mMethod->isStatic() ) {
		scope->define(IDENTIFIER_THIS, mThis);
	}

	const ParameterList& params = mMethod->provideSignature();
	// add parameters as locale variables
	for ( const auto& param : params ) {
		if ( param.name().empty() ) {
			// skip unnamed parameters
			continue;
		}

		Runtime::Object* object = mRepository->createInstance(param.type(), param.name(), param.typeConstraints());
		object->setIsReference(param.access() == AccessMode::ByReference);
		object->setMutability(param.mutability());

		scope->define(param.name(), object);
	}
}

Node* TreeGenerator::parseCondition(TokenIterator& start)
{
	auto* condition = parseExpression(start);

	for ( ; ; ) {
		const Token::Type::E op = start->type();
		if ( op != Token::Type::COMPARE_EQUAL &&
			 op != Token::Type::COMPARE_EQUAL_CONTENT &&
			 op != Token::Type::COMPARE_GREATER &&
			 op != Token::Type::COMPARE_GREATER_EQUAL &&
			 op != Token::Type::COMPARE_LESS &&
			 op != Token::Type::COMPARE_LESS_EQUAL &&
			 op != Token::Type::COMPARE_UNEQUAL &&
			 op != Token::Type::COMPARE_UNEQUAL_CONTENT ) {
			 return condition;
		}

		Token operation = (*start);
		Node* right = parseExpression(++start);

		if ( op == Token::Type::COMPARE_EQUAL_CONTENT ) {
			operation.resetContentTo("==");
			operation.resetTypeTo(Token::Type::COMPARE_EQUAL);
		}
		else if ( op == Token::Type::COMPARE_UNEQUAL ) {
			operation.resetContentTo("==");
			operation.resetTypeTo(Token::Type::COMPARE_EQUAL);
		}
		else if ( op == Token::Type::COMPARE_UNEQUAL_CONTENT ) {
			operation.resetContentTo("==");
			operation.resetTypeTo(Token::Type::COMPARE_EQUAL);
		}

		resolveType(start, condition, operation, right);


		const auto* lhs = dynamic_cast<Expression*>(condition);
		auto* rhs = dynamic_cast<Expression*>(right);

		// check if we are using a valid type
		Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(lhs->getResultType());
		if ( !blueprint ) {
			throw Designtime::Exceptions::SyntaxError("'" + lhs->getResultType() + "' is not a valid type", operation.position());
		}

		ParameterList params;
		params.emplace_back(Parameter::CreateDesigntime(ANONYMOUS_OBJECT, Common::TypeDeclaration(rhs->getResultType())));

		auto* exp = dynamic_cast<SymbolExpression*>(condition);

		if ( exp && blueprint->resolveMethod("operator" + operation.content(), params, false) ) {
			SymbolExpression* inner = exp;

			while ( inner->mSymbolExpression ) {
				inner = inner->mSymbolExpression;
			}

			inner->mSymbolExpression = new DesigntimeSymbolExpression("operator" + operation.content(), rhs->getResultType(), PrototypeConstraints(), false);
			inner->mSymbolExpression->mSurroundingScope = blueprint;

			ExpressionList methodParams;
			methodParams.emplace_back(rhs);

			condition = process_method(exp, (*start), methodParams);
		}
		else {
			if ( op == Token::Type::COMPARE_EQUAL_CONTENT || op == Token::Type::COMPARE_UNEQUAL_CONTENT ) {
				// content comparison requested but lhs type does not support this operator
				throw Designtime::Exceptions::SyntaxError("type '" + lhs->getResultType() + "' does not support content comparision operator for type '" + rhs->getResultType() + "' in " + operation.position().toString());
			}

			condition = new BooleanBinaryExpression(condition, operation, rhs);
		}

		// != operator is not defined but rather used as 'not =='
		if ( op == Token::Type::COMPARE_UNEQUAL || op == Token::Type::COMPARE_UNEQUAL_CONTENT ) {
			condition = new BooleanUnaryExpression(Token(Token::Type::OPERATOR_NOT), condition, UnaryExpression::ValueType::RValue);
		}
	}
}

Node* TreeGenerator::parseExpression(TokenIterator& start)
{
	auto* expr = parseFactor(start);

	for ( ; ; ) {
		const Token::Type::E op = start->type();
		if ( op != Token::Type::BITAND &&
			 op != Token::Type::BITCOMPLEMENT &&
			 op != Token::Type::BITOR &&
			 op != Token::Type::MATH_ADDITION &&
			 op != Token::Type::MATH_SUBTRACT &&
			 op != Token::Type::OPERATOR_SHIFT_LEFT &&
			 op != Token::Type::OPERATOR_SHIFT_RIGHT ) {
			return expr;
		}

		const Token operation = (*start);
		Node* right = parseFactor(++start);
		const std::string type = resolveType(start, expr, operation, right);


		const auto* lhs = dynamic_cast<Expression*>(expr);
		auto* rhs = dynamic_cast<Expression*>(right);

		auto* exp = dynamic_cast<SymbolExpression*>(expr);

		if ( !exp || exp->isAtomicType() ) {
			expr = new BinaryExpressionOwner(expr, operation, right, type);
			continue;
		}

		// check if we are using a valid type
		Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(lhs->getResultType());
		if ( !blueprint ) {
			throw Designtime::Exceptions::SyntaxError("'" + lhs->getResultType() + "' is not a valid type", operation.position());
		}

		SymbolExpression* inner = exp;
		while ( inner->mSymbolExpression ) {
			inner = inner->mSymbolExpression;
		}

		inner->mSymbolExpression = new DesigntimeSymbolExpression("operator" + operation.content(), rhs->getResultType(), PrototypeConstraints(), false);
		inner->mSymbolExpression->mSurroundingScope = blueprint;

		ExpressionList params;
		params.emplace_back(rhs);

		expr = process_method(exp, (*start), params);
	}
}

Node* TreeGenerator::parseFactor(TokenIterator &start)
{
	auto* factor = parseInfix(start);

	for ( ; ; ) {
		const Token::Type::E op = start->type();
		if ( op != Token::Type::MATH_DIVIDE &&
			 op != Token::Type::MATH_MODULO &&
			 op != Token::Type::MATH_MULTIPLY ) {
			return factor;
		}

		const Token operation = (*start);
		Node* right = parseInfix(++start);
		const std::string type = resolveType(start, factor, operation, right);


		const auto* lhs = dynamic_cast<Expression*>(factor);
		auto* rhs = dynamic_cast<Expression*>(right);

		auto* exp = dynamic_cast<SymbolExpression*>(factor);

		if ( !exp || exp->isAtomicType() ) {
			factor = new BinaryExpressionOwner(factor, operation, right, type);
			continue;
		}

		// check if we are using a valid type
		Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(lhs->getResultType());
		if ( !blueprint ) {
			throw Designtime::Exceptions::SyntaxError("'" + lhs->getResultType() + "' is not a valid type", operation.position());
		}

		SymbolExpression* inner = exp;
		while ( inner->mSymbolExpression ) {
			inner = inner->mSymbolExpression;
		}

		inner->mSymbolExpression = new DesigntimeSymbolExpression("operator" + operation.content(), rhs->getResultType(), PrototypeConstraints(), false);
		inner->mSymbolExpression->mSurroundingScope = blueprint;

		ExpressionList params;
		params.emplace_back(rhs);

		factor = process_method(exp, (*start), params);
	}
}

Node* TreeGenerator::parseInfix(TokenIterator &start)
{
	Node* infix = nullptr;
	const Token::Type::E op = start->type();

	// infix
	switch ( op ) {
		case Token::Type::MATH_ADDITION:
		case Token::Type::MATH_SUBTRACT: {		// infix +/- operators
			const Token operation = (*start);

			auto* exp = dynamic_cast<Expression*>( parseTerm(++start) );

			resolveType(start, exp->getResultType(), operation, std::string(_unary_));

			infix = new UnaryExpression(operation, exp, UnaryExpression::ValueType::RValue);
		} break;
		case Token::Type::OPERATOR_NOT: {		// infix ! operator
			const Token operation = (*start);

			infix = new BooleanUnaryExpression(operation, parseTerm(++start), UnaryExpression::ValueType::RValue);
		} break;
		default: {								// default term parsing
			infix = parseTerm(start);
		} break;
	}

	return parsePostfix(start, infix);
}

Node* TreeGenerator::parsePostfix(TokenIterator& start, Node* baseExp)
{
	Token::Type::E op = start->type();

	switch ( op ) {		// postfix (single repeat)
		case Token::Type::OPERATOR_IS:			// postfix is operator
			baseExp = processIsOperator(start, baseExp);
			break;
		case Token::Type::OPERATOR_RANGE:		// postfix .. operator
			baseExp = processPostfixRangeOperator(start, baseExp);
			break;
		case Token::Type::QUESTION_MARK:		// postfix ternary ? operator
			baseExp = processTernaryOperator(start, baseExp);
			break;
		default:
			// postfix (multiple repeat)
			for ( ; ; ) {
				op = start->type();
				if ( op != Token::Type::BRACKET_OPEN &&
					 op != Token::Type::OPERATOR_DECREMENT &&
					 op != Token::Type::OPERATOR_INCREMENT &&
					 op != Token::Type::OPERATOR_NOT &&
					 op != Token::Type::OPERATOR_SCOPE ) {
					return baseExp;
				}

				switch ( op ) {
					case Token::Type::BRACKET_OPEN: // postfix [] operator
						baseExp = processPostfixSubscriptOperator(start, baseExp);
						break;
					case Token::Type::OPERATOR_DECREMENT:
					case Token::Type::OPERATOR_INCREMENT:	// postfix --/++ operators for rvalue
						baseExp = processPostfixIncDecOperator(start, baseExp);
						break;
					case Token::Type::OPERATOR_NOT:	// postfix ! operator
						baseExp = processPostfixNotOperator(start, baseExp);
						break;
					case Token::Type::OPERATOR_SCOPE: // postfix . operator
						baseExp = processPostfixScopeOperator(start, baseExp);
						break;
					default:
						break;
				}
			}
			break;
	}

	return baseExp;
}

Node* TreeGenerator::parseTerm(TokenIterator& start)
{
	Node* term = nullptr;

	switch ( start->type() ) {
		case Token::Type::CONST_BOOLEAN: {
			term = new BooleanLiteralExpression(Utils::Tools::stringToBool(start->content()));
			++start;
		} break;
		case Token::Type::CONST_DOUBLE: {
			term = new DoubleLiteralExpression(Utils::Tools::stringToDouble(start->content()));
			++start;
		} break;
		case Token::Type::CONST_FLOAT: {
			term = new FloatLiteralExpression(Utils::Tools::stringToFloat(start->content()));
			++start;
		} break;
		case Token::Type::CONST_INTEGER: {
		    auto value = Utils::Tools::stringToInt(start->content());

			//if( value >= SHRT_MIN && value <= SHRT_MAX )
			//    term = new Int16LiteralExpression(value);
			//else
			if( value >= INT_MIN && value <= INT_MAX ) {
				term = new Int32LiteralExpression(value);
			}
			else {
				term = new Int64LiteralExpression(value);
			}

			++start;
		} break;
		case Token::Type::CONST_LITERAL: {
			term = new StringLiteralExpression(Runtime::AtomicValue(start->content()));
			++start;
		} break;
		case Token::Type::IDENTIFIER: {
			term = process_identifier(start, true);
		} break;
		case Token::Type::KEYWORD: {
			term = process_expression_keyword(start);
		} break;
		case Token::Type::PARENTHESIS_OPEN: {
			++start;	// consume operator token

			term = expression(start);

			expect(Token::Type::PARENTHESIS_CLOSE, start);
			++start;	// consume operator token
		} break;
		default:
			throw Designtime::Exceptions::SyntaxError("identifier, literal or constant expected but '" + start->content() + "' found", start->position());
	}

	return term;
}

void TreeGenerator::popScope()
{
	mStackFrame->popScope();
}

void TreeGenerator::popTokens()
{
	mStackFrame->popTokens();
}

/*
 * walk through global namespace and process all methods of all symbols
 */
void TreeGenerator::process(const MethodScope* scope)
{
	if ( !scope ) {
		throw Common::Exceptions::Exception("invalid scope symbol provided");
	}

	for ( auto it = scope->beginSymbols(); it != scope->endSymbols(); ++it ) {
		switch ( it->second->getSymbolType() ) {
			case Symbol::IType::MethodSymbol:
				throw Common::Exceptions::Exception("invalid symbol found: " + it->second->getName());
			case Symbol::IType::BluePrintObjectSymbol:
				processBluePrint(dynamic_cast<Designtime::BluePrintObject*>(it->second));
				break;
			case Symbol::IType::NamespaceSymbol:
				processNamespace(dynamic_cast<Common::Namespace*>(it->second));
				break;
			case Symbol::IType::ObjectSymbol:
				break;	// ignore runtime symbols
		}
	}

	if ( scope->beginMethods() != scope->endMethods() ) {
		for ( auto it = scope->beginMethods(); it != scope->endMethods(); ++it ) {
			processMethod( dynamic_cast<Common::Method*>( (*it) ) );
		}
	}
}

/*
 * walk through a blueprint and process all members and methods
 */
void TreeGenerator::processBluePrint(const Designtime::BluePrintObject* object)
{
	if ( !object ) {
		throw Common::Exceptions::Exception("invalid blueprint symbol provided");
	}
	if ( object->isInterface() ) {
		// interfaces have no implementation, so there's nothing to parse; adieu..
		return;
	}
	if ( object->provideMethods().empty() && object->provideSymbols().empty() ) {
		// an object without methods and symbols... maybe a primitive?
		return;
	}
	if ( !object->getPrototypeConstraints().empty() ) {
		// skip prototypes
		return;
	}

	process( object );
}

/*
 * generates the AST for a single function/method
 */
void TreeGenerator::processMethod(Common::Method* method)
{
	if ( !method ) {
		throw Common::Exceptions::Exception("invalid method symbol provided");
	}
	if ( method->isAbstractMethod() || method->isExtensionMethod() || method->isNotImplemented() ) {
		// abstract, extension or not implemented methods have no implementation, so there's nothing to parse...
		return;
	}

	try {
		method->setRootNode(
			generateAST( method )
		);
	}
	catch ( Common::Exceptions::Exception& e ) {
		if ( !mCollectErrors ) {
			// rethrow error
			throw;
		}

		// increment error count
		mErrorCount++;

		// write error to log device
		OSerror( e.what() );
	}
}

/*
 * walks through a complete namespace with all blueprints & methods
 */
void TreeGenerator::processNamespace(const Common::Namespace* space)
{
	if ( !space ) {
		throw Common::Exceptions::Exception("invalid namespace symbol provided");
	}

	process( space );
}

/*
 * loop through all tokens and redirect to the corresponding method
 */
Statements* TreeGenerator::process(TokenIterator& token, TokenIterator end)
{
	if ( token == end ) {
		// empty method provided
		return nullptr;
	}

	int reachedControlFlowChanges = 0;
	auto* statements = new Statements((*token));

	while ( (token != end) && (token->type() != Token::Type::ENDOFFILE) ) {
		if ( reachedControlFlowChanges == 1 ) {
			OSinfo("Unreachable code detected, the following code will never be executed in " + token->position().toString());
			reachedControlFlowChanges++;
		}

		Node* node = process_statement(token);
		if ( node ) {
			statements->mNodes.push_back(node);

			if ( dynamic_cast<ControlFlowStatement*>(node) ) {
				reachedControlFlowChanges++;
			}
		}
	}

	if ( statements->mNodes.empty() ) {
		delete statements;
		statements = nullptr;
	}

	return statements;
}

Node* TreeGenerator::processIsOperator(TokenIterator& start, Node* baseExp) const
{
	++start;

	SymbolExpression* symbol = resolveWithExceptions(start, getScope());

	auto* rhs = dynamic_cast<DesigntimeSymbolExpression*>(symbol);

	std::string type = symbol->getResultType();
	if ( rhs ) {
		type = Designtime::Parser::buildRuntimeConstraintTypename(type, rhs->mConstraints);
	}

	return new IsExpression(baseExp, type);
}

Node* TreeGenerator::processPostfixIncDecOperator(TokenIterator& start, Node* baseExp)
{
	const Token operation = (*start);
	++start;

	Node* postfix = new UnaryExpression(operation, baseExp, UnaryExpression::ValueType::RValue);

/*
	Expression* baseExp = dynamic_cast<Expression*>(postfix);
	if ( !baseExp ) {
		throw Designtime::Exceptions::SyntaxError("invalid expression type detected!", start->position());
	}

	postfix = process_incdecrement(start, baseExp);
*/

	return postfix;
}

Node* TreeGenerator::processPostfixNotOperator(TokenIterator& start, Node* baseExp)
{
	//throw Common::Exceptions::NotSupported("postfix ! operator not supported", start->position());

	++start;

	return new UnaryExpression(Token(Token::Type::OPERATOR_VALIDATE), baseExp, UnaryExpression::ValueType::RValue);
}

Node* TreeGenerator::processPostfixObjectOperator(const std::string& objectType, TokenIterator& start, Expression* baseExp)
{
	Designtime::BluePrintObject* scope = mRepository->findBluePrintObject(objectType);
	if ( !scope ) {
		throw Designtime::Exceptions::SyntaxError("to use operators on literals System." + objectType + " has to be imported", start->position());
	}

	SymbolExpression* stringExp = new DesigntimeSymbolExpression(RESERVED_WORD_CONSTRUCTOR, _void, PrototypeConstraints(), false);
	stringExp->mSurroundingScope = scope;

	ExpressionList params;
	params.push_back(baseExp);

	auto* newExp = new NewExpression(objectType, process_method(stringExp, *start, params));

	SymbolExpression* symbolExpression = resolve(start, scope, true, Visibility::Public);
	if ( !symbolExpression ) {
		throw Designtime::Exceptions::SyntaxError("invalid symbol '" + start->content() + "' for type '" + objectType + "' detected!", start->position());
	}

	if ( start->type() == Token::Type::PARENTHESIS_OPEN ) {
		MethodExpression* method = process_method(symbolExpression, start);

		return new ScopeExpression(newExp, method, method->getResultType());
	}

	return new ScopeExpression(newExp, symbolExpression, symbolExpression->getResultType());
}

Node* TreeGenerator::processPostfixRangeOperator(TokenIterator& start, Node* baseExp)
{
	++start;

	auto* lhs = dynamic_cast<Expression*>(baseExp);
	auto* rhs = dynamic_cast<Expression*>(expression(start));

	// validate left expression (has to be integer literal expression)
	if ( !lhs || ( lhs->getResultType() != _int16 && lhs->getResultType() != _int32 ) ) {
		throw Designtime::Exceptions::SyntaxError("Range operator requires integer expression on left side", start->position());
	}

	// validate right expression (has to be integer literal expression)
	if ( !rhs || ( rhs->getResultType() != _int16 && lhs->getResultType() != _int32 ) ) {
		throw Designtime::Exceptions::SyntaxError("Range operator requires integer expression on right side", start->position());
	}

	SymbolExpression* rangeExp = new DesigntimeSymbolExpression(RESERVED_WORD_CONSTRUCTOR, _void, PrototypeConstraints(), false);
	rangeExp->mSurroundingScope = mRepository->findBluePrintObject(std::string("Range"));

	if ( !rangeExp->mSurroundingScope ) {
		throw Designtime::Exceptions::SyntaxError("to use range operator System.Collections.Range has to be imported", start->position());
	}

	ExpressionList params;
	params.push_back(lhs);
	params.push_back(rhs);

	return new NewExpression("Range", process_method(rangeExp, *start, params));
}

Node* TreeGenerator::processPostfixScopeOperator(TokenIterator& start, Node* baseExp)
{
	++start;

	auto* infixPostfix = dynamic_cast<Expression*>(baseExp);
	if ( !infixPostfix ) {
		throw Designtime::Exceptions::SyntaxError("invalid expression type detected!", start->position());
	}

	// handle literal types (like int, string, etc.)
	if ( infixPostfix->getResultType() == _bool ) {
		return processPostfixObjectOperator(std::string(_bool_object), start, infixPostfix);
	}
	if ( infixPostfix->getResultType() == _double ) {
		return processPostfixObjectOperator(std::string(_double_object), start, infixPostfix);
	}
	if ( infixPostfix->getResultType() == _float ) {
		return processPostfixObjectOperator(std::string(_float_object), start, infixPostfix);
	}
	if ( infixPostfix->getResultType() == _int16 ) {
		return processPostfixObjectOperator(std::string(_int_object), start, infixPostfix);
	}
	if ( infixPostfix->getResultType() == _int32 ) {
		return processPostfixObjectOperator(std::string(_int_object), start, infixPostfix);
	}
	if ( infixPostfix->getResultType() == _string ) {
		return processPostfixObjectOperator(std::string(_string_object), start, infixPostfix);
	}

	Designtime::BluePrintObject* scope = mRepository->findBluePrintObject(infixPostfix->getResultType());
	if ( !scope ) {
		throw Designtime::Exceptions::SyntaxError("invalid type '" + infixPostfix->getResultType() + "' detected!", start->position());
	}

	SymbolExpression* symbolExpression = resolve(start, scope, true, Visibility::Public);
	if ( !symbolExpression ) {
		throw Designtime::Exceptions::SyntaxError("invalid symbol '" + start->content() + "' for type '" + infixPostfix->getResultType() + "' detected!", start->position());
	}

	if ( start->type() == Token::Type::PARENTHESIS_OPEN ) {
		MethodExpression* method = process_method(symbolExpression, start);

		return new ScopeExpression(infixPostfix, method, method->getResultType());
	}

	return new ScopeExpression(infixPostfix, symbolExpression, symbolExpression->getResultType());
}

Node* TreeGenerator::processPostfixSubscriptOperator(const TokenIterator& start, Node* /*baseExp*/)
{
	// postfix operator[]
	throw Common::Exceptions::NotSupported("postfix [] operator not supported", start->position());
}

Node* TreeGenerator::processTernaryOperator(TokenIterator& start, Node* baseExp)
{
	++start;

	Node* condition = baseExp;
	Node* first = nullptr;
	Node* second = nullptr;

	// determine the type of the ternary operator
	if ( start->type() == Token::Type::COLON ) {
		// use short ternary operator: <expression> ?: <expression>
		first = condition;
	}
	else {
		// use long ternary operator: <expression> ? <expression> : <expression>
		first = expression(start);
	}

	expect(Token::Type::COLON, start);
	++start;

	second = expression(start);

	auto* ternaryExpression = new TernaryExpression(condition, first, second);
	if ( ternaryExpression->getResultType() != ternaryExpression->getSecondResultType() ) {
		throw Designtime::Exceptions::SyntaxError("expression results for first ('" + ternaryExpression->getResultType() + "') and second ('" + ternaryExpression->getSecondResultType() + "') expression don't match", start->position());
	}

	return ternaryExpression;
}

/*
 * syntax:
 * assert( <expression> );
 */
Statement* TreeGenerator::process_assert(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);
	Node* message{ nullptr };

	if ( token->type() == Token::Type::COMMA ) {
	   ++token;

	   message = expression(token);
	}

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	return new AssertStatement(start, exp, message);
}

/*
 * syntax:
 * <lvalue> = <rvalue>
 */
Node* TreeGenerator::process_assignment(TokenIterator& token)
{
    auto* expr = dynamic_cast<Expression*>( expression( token ) );

    auto* assignment = dynamic_cast<AssignmentExpression*>( expr );
    if ( assignment ) {
        auto* lhs = assignment->mLHS;
        auto* rhs = assignment->mRHS;

        assignment->mLHS = nullptr;
        assignment->mRHS = nullptr;
        delete assignment;

        return new AssignmentStatement( (*token), lhs, rhs );
    }

    return expr;
}

/*
 * syntax:
 * <lvalue> = <rvalue>
 */
Expression* TreeGenerator::process_assignment_expression(TokenIterator& token, SymbolExpression* lhs)
{
	auto op = token;

	const Token assignment(Token::Category::Assignment, Token::Type::ASSIGN, "=", op->position());

	auto* rhs = dynamic_cast<Expression*>(expression(++token));

	SymbolExpression* inner = lhs;
	while ( inner->mSymbolExpression ) {
		inner = inner->mSymbolExpression;
	}

	if ( op->type() != Token::Type::ASSIGN ) {
		Token operation;

		switch ( op->type() ) {
			case Token::Type::ASSIGN_ADDITION:      operation = Token(Token::Category::Operator, Token::Type::MATH_ADDITION, "+", op->position()); break;
			case Token::Type::ASSIGN_BITAND:        operation = Token(Token::Category::Operator, Token::Type::BITAND, "&", op->position()); break;
			case Token::Type::ASSIGN_BITCOMPLEMENT: operation = Token(Token::Category::Operator, Token::Type::BITCOMPLEMENT, "~", op->position()); break;
			case Token::Type::ASSIGN_BITOR:         operation = Token(Token::Category::Operator, Token::Type::BITOR, "|", op->position()); break;
			case Token::Type::ASSIGN_DIVIDE:        operation = Token(Token::Category::Operator, Token::Type::MATH_DIVIDE, "/", op->position()); break;
			case Token::Type::ASSIGN_MODULO:        operation = Token(Token::Category::Operator, Token::Type::MATH_MODULO, "%", op->position()); break;
			case Token::Type::ASSIGN_MULTIPLY:      operation = Token(Token::Category::Operator, Token::Type::MATH_MULTIPLY, "*", op->position()); break;
			case Token::Type::ASSIGN_SUBTRACT:      operation = Token(Token::Category::Operator, Token::Type::MATH_SUBTRACT, "-", op->position()); break;
			default: throw Designtime::Exceptions::SyntaxError("assignment type expected", token->position());
		}

		if ( inner->isAtomicType() ) {
			rhs = new BinaryExpressionNoLeftOwner( lhs, operation, rhs, resolveType(token, lhs, operation, rhs) );
		}
		else {
			// check if we are using a valid type
			Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(lhs->getResultType());
			if ( !blueprint ) {
				throw Designtime::Exceptions::SyntaxError("'" + lhs->getResultType() + "' is not a valid type", operation.position());
			}

			SymbolExpression* sym = new DesigntimeSymbolExpression(lhs->mName, lhs->getResultType(), PrototypeConstraints(), false);
			sym->mSurroundingScope = lhs->mSurroundingScope;
			sym->mSymbolExpression = new DesigntimeSymbolExpression("operator" + operation.content(), resolveType(token, lhs, operation, rhs), PrototypeConstraints(), false);
			sym->mSymbolExpression->mSurroundingScope = blueprint;

			ExpressionList params;
			params.emplace_back(rhs);

			rhs = process_method(sym, (*token), params);
		}
	}

	if ( lhs->isMember() && mMethod->isConstMethod() ) {
		throw Common::Exceptions::ConstCorrectnessViolated("tried to modify member symbol '" + lhs->innerName() + "' in const method", op->position());
	}

	if ( lhs->isConst() && !(mAllowConstModify && lhs->isMember()) ) {
		throw Common::Exceptions::ConstCorrectnessViolated("tried to modify const symbol '" + lhs->innerName() + "'", op->position());
	}

/*
	if ( !lhs->isConst() && !lhs->isAtomicType() && rhs->isInnerConst() ) {
		throw Common::Exceptions::ConstCorrectnessViolated("tried to assign const type '" + rhs->getResultType() + "' to non-const symbol '" + lhs->innerName() + "'", op->position());
	}
*/

	if ( lhs->isAtomicType() || inner->getResultType() == rhs->getResultType() ) {
		return new AssignmentExpression(lhs, rhs, resolveType(token, lhs, assignment, rhs));
	}

	// check if we are using a valid type
	Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(lhs->getResultType());
	if ( !blueprint ) {
		throw Designtime::Exceptions::SyntaxError("'" + lhs->getResultType() + "' is not a valid type", token->position());
	}

	inner->mSymbolExpression = new DesigntimeSymbolExpression("operator=", lhs->getResultType(), PrototypeConstraints(), false);
	inner->mSymbolExpression->mSurroundingScope = blueprint;

	ExpressionList params;
	params.emplace_back(rhs);

	return process_method(lhs, (*token), params);
}

/*
 * syntax:
 * break;
 */
Statement* TreeGenerator::process_break(TokenIterator& token)
{
	const Token start = (*token);
	mControlFlow = Runtime::ControlFlow::Break;

	if ( !mStackFrame->allowBreakAndContinue() ) {
		throw Common::Exceptions::ControlFlowException("break not allowed here", token->position());
	}

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new BreakStatement(start);
}

/*
 * syntax:
 * "cast<" <typename> ">(" <expression> ")"
 */
Expression* TreeGenerator::process_cast(TokenIterator& token)
{
	expect(Token::Type::COMPARE_LESS, token);
	++token;

	auto* targetExp = dynamic_cast<DesigntimeSymbolExpression*>(resolve(token, getScope(), false, Visibility::Public));
	if ( !targetExp ) {
		throw Common::Exceptions::InvalidSymbol(token->content(), token->position());
	}

	const std::string type{ targetExp->getResultType() };
	const PrototypeConstraints constraints{ targetExp->mConstraints };

	const Common::TypeDeclaration typeName(type, constraints);

	mRepository->prepareType(typeName);

	expect(Token::Type::COMPARE_GREATER, token);
	++token;

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* sourceExp = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	//resolveType( token, targetExp, Token( Token::Type::ASSIGN, "=" ), sourceExp );
	resolveType(token, targetExp, Token( Token::Type::TYPECAST, "from" ), sourceExp );

	// delete resolved symbol expression as it is not needed any more
	delete targetExp;

	return new TypecastExpression(Designtime::Parser::buildRuntimeConstraintTypename(type, constraints), sourceExp);
}

/*
 * syntax:
 * continue;
 */
Statement* TreeGenerator::process_continue(TokenIterator& token)
{
	const Token start = (*token);
	mControlFlow = Runtime::ControlFlow::Continue;

	if ( !mStackFrame->allowBreakAndContinue() ) {
		throw Common::Exceptions::ControlFlowException("continue not allowed here", token->position());
	}

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new ContinueStatement(start);
}

/*
 * syntax:
 * copy <expression>[;]
 */
Expression* TreeGenerator::process_copy(TokenIterator& token)
{
	auto start = token;

	auto* exp = dynamic_cast<RuntimeSymbolExpression*>(expression(token));
	if ( !exp ) {
		throw Common::Exceptions::InvalidSymbol("invalid runtime symbol detected", start->position());
	}

	SymbolExpression* inner = exp;
	for ( ; ; ) {
		if ( inner->mSymbolExpression ) {
			inner = inner->mSymbolExpression;
		}
		else {
			auto type = exp->getResultType();

			Designtime::BluePrintObject* obj = mRepository->findBluePrintObject(type);
			if ( !obj ) {
				throw Common::Exceptions::UnknownIdentifier("unknown identifier '" + type + "'", token->position());
			}

			inner->mSymbolExpression = new RuntimeSymbolExpression("Copy", type, true, true, obj->isAtomicType());
			inner->mSymbolExpression->mSurroundingScope = obj;

			if ( !inner->mSymbolExpression->mSurroundingScope ) {
				throw Common::Exceptions::UnknownIdentifier("unknown identifier '" + type + "'", token->position());
			}
			break;
		}
	}

	return new CopyExpression(exp->getResultType(), process_method(exp, (*token), ExpressionList()));
}

/*
 * syntax:
 * delete <expression>;
 */
Statement* TreeGenerator::process_delete(TokenIterator& token)
{
	const Token start = (*token);

	Node* exp = expression(token);

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new DeleteStatement(start, exp);
}

/*
 * syntax:
 * exit( <expression> );
 */
Statement* TreeGenerator::process_exit(TokenIterator& token)
{
	const Token start = (*token);
	mControlFlow = Runtime::ControlFlow::ExitProgram;

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new ExitStatement(start, exp);
}

Expression* TreeGenerator::process_expression_keyword(TokenIterator& token)
{
	Expression* expr = nullptr;

	const std::string keyword = (token++)->content();

	if ( keyword == KEYWORD_CAST ) {
		expr = process_cast(token);
	}
	else if ( keyword == KEYWORD_COPY ) {
		expr = process_copy(token);
	}
	else if ( keyword == KEYWORD_NEW ) {
		expr = process_new(token);
	}
	else if ( keyword == KEYWORD_STREVAL ) {
		expr = process_streval(token);
	}
	else if ( keyword == KEYWORD_TYPEID ) {
		expr = process_typeid(token);
	}
	else {
		throw Designtime::Exceptions::SyntaxError("invalid token '" + token->content() + "' found", token->position());
	}

	return expr;
}

/*
 * syntax:
 * for ( [<expression>]; [<condition>]; [<expression>] ) <statement>
 */
Statement* TreeGenerator::process_for(TokenIterator& token)
{
	const Token start = (*token);

	pushScope();

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	// Initialization parsing
	// {
	Node* initialization = nullptr;
	if ( token->type() != Token::Type::SEMICOLON ) {
		initialization = process_statement(token);
	}

	++token;
	// }

	// Condition parsing
	// {
	Node* condition = nullptr;
	if ( token->type() != Token::Type::SEMICOLON ) {
		condition = expression(token);

		if ( dynamic_cast<AssignmentExpression*>(condition) ) {
			OSwarn("Detected assignment expression that is used as conditional expression in " + token->position().toString());
		}
	}

	++token;
	// }

	// Iteration parsing
	// {
	Node* iteration = nullptr;
	if ( token->type() != Token::Type::PARENTHESIS_CLOSE ) {
		iteration = process_statement(token, true);
	}

	++token;
	// }

	// Body parsing
	Node* loopBody = process_statement(token, true);

	popScope();

	return new ForStatement(start, initialization, condition, iteration, loopBody);
}

/*
 * syntax:
 * foreach ( <type definition> <identifier> : <expression> ) <statement>
 */
Statement* TreeGenerator::process_foreach(TokenIterator& token)
{
	const Token start = (*token);

	pushScope();

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	TypeDeclaration* typeDeclaration = process_type(token, Initialization::NotAllowed);

	mRepository->prepareType(Common::TypeDeclaration(typeDeclaration->mType, typeDeclaration->mConstraints));

	expect(Token::Type::COLON, token);
	++token;

	MethodExpression* getIteratorExpression = nullptr;
	MethodExpression* hasNextExpression = nullptr;
	MethodExpression* nextExpression = nullptr;

	auto* collectionExpression = dynamic_cast<Expression*>(parseExpression(token));
	if ( !collectionExpression ) {
		throw Designtime::Exceptions::SyntaxError("invalid collection expression!", token->position());
	}

	Designtime::BluePrintObject* collection = mRepository->findBluePrintObject(collectionExpression->getResultType());
	Designtime::BluePrintObject* iterator = nullptr;

	if ( collection && collection->isOfType("Iterator") ) {
		// we received an iterator instead of a collection
		iterator = collection;
		collection = nullptr;

		getIteratorExpression = dynamic_cast<MethodExpression*>(collectionExpression);
		if ( !getIteratorExpression ) {
			throw Designtime::Exceptions::SyntaxError("method expression expected but expression of type " + Expression::ExpressionType::ToString(collectionExpression->getExpressionType()) + " found", token->position());
		}

		collectionExpression = nullptr;
	}
	else {
		// check if this expression offers an iterator
		if ( !collection || !collection->isIterable() ) {
			throw Designtime::Exceptions::SyntaxError(collectionExpression->getResultType() + " is not iterable", token->position());
		}

		auto* getIteratorMethod = dynamic_cast<Common::Method*>(collection->resolveMethod("getIterator", ParameterList(), false, Visibility::Public));
		if ( !getIteratorMethod ) {
			throw Designtime::Exceptions::SyntaxError(collectionExpression->getResultType() + " has no 'getIterator' method", token->position());
		}

		// check if iterator is a valid type
		iterator = mRepository->findBluePrintObject(getIteratorMethod->ReturnType());

		{	// look up "getIterator" method in given collection
			SymbolExpression* expr = new DesigntimeSymbolExpression(getIteratorMethod->getName(), getIteratorMethod->QualifiedTypename(), PrototypeConstraints(), false);
			expr->mSurroundingScope = collection;

			getIteratorExpression = process_method(expr, *token, ExpressionList());
		}
	}

	if ( !iterator ) {
		throw Designtime::Exceptions::SyntaxError("no iterator found", token->position());
	}

	{	// look up "hasNext" method in given iterator
		SymbolExpression* expr = new DesigntimeSymbolExpression("hasNext", _bool, PrototypeConstraints(), true);
		expr->mSurroundingScope = iterator;

		hasNextExpression = process_method(expr, *token, ExpressionList());
	}

	{	// look up "next" method in given iterator
		SymbolExpression* expr = new DesigntimeSymbolExpression("next", typeDeclaration->mType, PrototypeConstraints(), false);
		expr->mSurroundingScope = iterator;

		nextExpression = process_method(expr, *token, ExpressionList());

		// validate result type
		//resolveType(typeDeclaration->mType, Token(Token::Category::Operator, Token::Type::ASSIGN, "=", token->position()), nextExpression->getResultType());
	}

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	// Body parsing
	// {
	Node* loopBody = process_statement(token, true);
	// }

	popScope();

	return new ForeachStatement(start, typeDeclaration, collectionExpression, getIteratorExpression, hasNextExpression, nextExpression, loopBody);
}

/*
 * executes a method, processes an assignment and instantiates new types
 */
Node* TreeGenerator::process_identifier(TokenIterator& token, bool allowTypeCast)
{
	Node* node = nullptr;

	auto old = token;
	SymbolExpression* symbol = resolveWithThis(token, getScope());
	auto op = token;

	// type cast (followed by expression, identifier, literal, 'copy' or 'new' keyword)
	if ( allowTypeCast &&
		((op->category() == Token::Category::Constant || op->type() == Token::Type::IDENTIFIER || op->type() == Token::Type::KEYWORD) ||
		 (dynamic_cast<DesigntimeSymbolExpression*>(symbol) && dynamic_cast<DesigntimeSymbolExpression*>(symbol)->isPrototype()))
		) {
		//OSinfo("C-style typecasts will soon be deprecated");

		mRepository->prepareType(Common::TypeDeclaration(symbol->getResultType(), dynamic_cast<DesigntimeSymbolExpression*>(symbol)->mConstraints));

		std::string type = symbol->getResultType();
		if ( dynamic_cast<DesigntimeSymbolExpression*>(symbol) ) {
			type = Designtime::Parser::buildRuntimeConstraintTypename(type, dynamic_cast<DesigntimeSymbolExpression*>(symbol)->mConstraints);
		}

		node = new TypecastExpression(type, expression(token));					// this processes all following expressions before casting
		//node = new TypecastExpression(type, parseInfix(token));		// this casts first and does not combine the subsequent expressions with this one

		// delete resolved symbol expression as it is not needed any more
		delete symbol;
	}
	// type declaration
	else if ( !allowTypeCast &&
		((op->type() == Token::Type::IDENTIFIER) ||
		 (dynamic_cast<DesigntimeSymbolExpression*>(symbol) && dynamic_cast<DesigntimeSymbolExpression*>(symbol)->isPrototype()))
		) {
		// delete resolved symbol expression as it is not needed any more
		delete symbol;

		node = process_type(old, Initialization::Allowed);

		token = old;
	}
	// assignment
	else if ( op->category() == Token::Category::Assignment ) {
		node = process_assignment_expression(token, symbol);
	}
	// method call
	else if ( op->type() == Token::Type::PARENTHESIS_OPEN ) {
		node = process_method(symbol, token);
	}
	// subscript [] operator
	else if ( op->type() == Token::Type::BRACKET_OPEN ) {
		node = process_subscript(token, symbol);
	}
	// --/++ for lvalue
	else if ( op->type() == Token::Type::OPERATOR_DECREMENT || op->type() == Token::Type::OPERATOR_INCREMENT ) {
		node = process_incdecrement(token, symbol);
	}
	// symbol usage
	else {
		node = symbol;
	}

	return node;
}

/*
 * syntax:
 * if ( <expression> ) { ... }
 * else { ... }
 */
Statement* TreeGenerator::process_if(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	if ( dynamic_cast<AssignmentExpression*>(exp) ) {
		OSwarn("Detected assignment expression that is used as conditional expression in " + token->position().toString());
	}

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	Node* ifBlock = process_statement(token);

	Node* elseBlock = nullptr;
	if ( token != getTokens().end() &&
		 token->type() == Token::Type::KEYWORD && token->content() == KEYWORD_ELSE ) {
		++token;

		elseBlock = process_statement(token);
	}

	return new IfStatement(start, exp, ifBlock, elseBlock);
}

Expression* TreeGenerator::process_incdecrement(TokenIterator& token, Expression* lhs)
{
	if ( lhs->isConst() && !(mAllowConstModify && lhs->isMember()) ) {
		throw Common::Exceptions::ConstCorrectnessViolated("tried to modify const symbol '" + token->content() + "'", token->position());
	}

	if ( lhs->isAtomicType() ) {
		return new UnaryExpression((*token++), lhs, UnaryExpression::ValueType::LValue);
	}


	auto* symbol = dynamic_cast<SymbolExpression*>(lhs);
	if ( !symbol ) {
		throw Designtime::Exceptions::SyntaxError("invalid expression type detected!", token->position());
	}

	// check if we are using a valid type
	Designtime::BluePrintObject* type = mRepository->findBluePrintObject(symbol->getResultType());
	if ( !type ) {
		throw Designtime::Exceptions::SyntaxError("'" + symbol->getResultType() + "' is not a valid type", token->position());
	}

	symbol->mSymbolExpression = new DesigntimeSymbolExpression("operator" + token->content(), _void, PrototypeConstraints(), false);
	symbol->mSymbolExpression->mSurroundingScope = type;

	++token;

	return process_method(symbol, (*token), ExpressionList());
}

Statement* TreeGenerator::process_keyword(TokenIterator& token)
{
	Statement* statement = nullptr;

	const std::string keyword{ (token++)->content() };

	if ( keyword == KEYWORD_ASSERT ) {
		statement = process_assert(token);
	}
	else if ( keyword == KEYWORD_BREAK ) {
		statement = process_break(token);
	}
	else if ( keyword == KEYWORD_CONTINUE ) {
		statement = process_continue(token);
	}
	else if ( keyword == KEYWORD_DELETE ) {
		statement = process_delete(token);
	}
	else if ( keyword == KEYWORD_EXIT ) {
		statement = process_exit(token);
	}
	else if ( keyword == KEYWORD_FOR ) {
		statement = process_for(token);
	}
	else if ( keyword == KEYWORD_FOREACH ) {
		statement = process_foreach(token);
	}
	else if ( keyword == KEYWORD_IF ) {
		statement = process_if(token);
	}
	else if ( keyword == KEYWORD_PRINT ) {
		statement = process_print(token);
	}
	else if ( keyword == KEYWORD_RETURN ) {
		statement = process_return(token);
	}
	else if ( keyword == KEYWORD_SWITCH ) {
		statement = process_switch(token);
	}
	else if ( keyword == KEYWORD_THROW ) {
		statement = process_throw(token);
	}
	else if ( keyword == KEYWORD_TRY ) {
		statement = process_try(token);
	}
	else if ( keyword == KEYWORD_VAR ) {
		statement = process_var(token);
	}
	else if ( keyword == KEYWORD_WHILE ) {
		statement = process_while(token);
	}
	else {
		throw Designtime::Exceptions::SyntaxError("invalid keyword '" + token->content() + "' found", token->position());
	}

	return statement;
}

/*
 * syntax:
 * <type> <identifier>(<parameter list>);
 */
MethodExpression* TreeGenerator::process_method(SymbolExpression* symbol, TokenIterator& token)
{
	const Token start = (*token);

	auto tmp = token;

	auto opened = findNext(tmp, Token::Type::PARENTHESIS_OPEN);
	auto closed = findNextBalancedParenthesis(++opened);

	ExpressionList params;

	tmp = opened;
	// loop through all parameters separated by commas
	while ( tmp != closed ) {
		params.push_back(
			expression(tmp)
		);

		if ( std::distance(tmp, closed) <= 0 ) {
			break;
		}
		tmp = findNext(tmp, Token::Type::COMMA);
		if ( std::distance(tmp, closed) < 0 ) {
			break;
		}
		tmp++;
	}

	token = ++closed;

	return process_method(symbol, start, params);
}

MethodExpression* TreeGenerator::process_method(SymbolExpression* symbol, const Token& token, const ExpressionList& expressions)
{
	ParameterList params;
	for ( const auto& expr : expressions ) {
		params.emplace_back(Parameter::CreateDesigntime(
			ANONYMOUS_OBJECT,
			Common::TypeDeclaration(dynamic_cast<Expression*>(expr)->getResultType(), PrototypeConstraints(), dynamic_cast<Expression*>(expr)->isConst() ? Mutability::Const : Mutability::Modify),
			Runtime::AtomicValue(),
			false,
			dynamic_cast<Expression*>(expr)->isConst() ? Mutability::Const : Mutability::Modify,
			dynamic_cast<Expression*>(expr)->isAtomicType() ? AccessMode::ByValue : AccessMode::ByReference
		));
	}

	auto* method = dynamic_cast<Common::Method*>(resolveMethod(symbol, params, Visibility::Private));
	if ( !method ) {
		// provide a list of similar methods, so the user can check if just one of the parameter types is used incorrectly
		auto methods = provideSimilarMethods( symbol );
		for ( auto& similarMethod : methods ) {
			OSinfo( "Found similar method: " + similarMethod->ToString() );
		}

		throw Common::Exceptions::UnknownIdentifier("method '" + symbol->toString() + "( " + toString(params) + " )' not found", token.position());
	}

	// validate parameters
	const ParameterList& expectedParams = method->provideSignature();
	auto expectedIt = expectedParams.cbegin();
	auto providedIt = params.cbegin();
	for ( ; expectedIt != expectedParams.cend(); ++expectedIt ) {
		if ( providedIt != params.end() ) {
			// validate constness
			if ( expectedIt->mAccessMode == AccessMode::ByReference &&
				 (expectedIt->mMutability == Mutability::Modify && providedIt->mMutability == Mutability::Const) ) {
				throw Common::Exceptions::ConstCorrectnessViolated("expected a modifiable by reference parameter", token.position());
			}

/* temporarily deactivated but this should be turned on again
			// validate access mode
			if ( expectedIt->mAccessMode == AccessMode::ByReference && providedIt->mAccessMode != AccessMode::ByReference ) {
				throw Common::Exceptions::AccessMode("expected a by reference parameter", token.position());
			}
*/

			++providedIt;
			continue;
		}

		// not enough parameters provided; this is okay because our called method can have default parameters
		break;
	}

	// prevent calls to modifiable methods from const methods
	if ( mMethod->isConstMethod() && mMethod->getEnclosingScope() == method->getEnclosingScope() && !method->isConstMethod() && method->getMethodType() == MethodType::Method ) {
		throw Common::Exceptions::ConstCorrectnessViolated("only calls to const methods are allowed in const method '" + mMethod->getFullScopeName() + "'", token.position());
	}

	// prevent calls to modifiable method from const symbol (exception: constructors are allowed)
	if ( symbol->isConst() && !method->isConstMethod() ) {
		throw Common::Exceptions::ConstCorrectnessViolated("only calls to const methods are allowed from within const symbol '" + mMethod->getFullScopeName() + "'", token.position());
	}

	// prevent calls to non-static methods from static methods
	if ( mMethod->getEnclosingScope() == method->getEnclosingScope() && mMethod->isStatic() && !method->isStatic() && method->getMethodType() == MethodType::Method ) {
		throw Common::Exceptions::StaticException("non-static method \"" + method->ToString() + "\" called from static method \"" + mMethod->getFullScopeName() + "\"", token.position());
	}

	// evaluate language feature state of the called method
	switch ( method->getLanguageFeatureState() ) {
		case LanguageFeatureState::Deprecated: OSinfo("executed method '" + method->getFullScopeName() + "' is marked as deprecated in " + token.position().toString()); break;
		case LanguageFeatureState::NotImplemented: throw Common::Exceptions::MethodNotImplemented("executed method '" + method->getFullScopeName() + "' is marked as not implemented", token.position()); break;
		case LanguageFeatureState::Stable: /* this is the normal language feature state, so there is no need to log anything here */ break;
		case LanguageFeatureState::Unspecified: throw Common::Exceptions::Exception("unknown language feature state set for executed method '" + method->getFullScopeName() + "'", token.position()); break;
		case LanguageFeatureState::Unstable: OSwarn("executed method '" + method->getFullScopeName() + "' is marked as unstable in " + token.position().toString()); break;
	}

	return new MethodExpression(symbol, expressions, method->QualifiedTypename(), method->isConst(), method->getEnclosingScope() == mMethod->getEnclosingScope());
}

/*
 * syntax:
 * new <Typename>([<parameter list>]);
 */
Expression* TreeGenerator::process_new(TokenIterator& token)
{
	SymbolExpression* exp = resolveWithExceptions(token, getScope());

	std::string type;

	SymbolExpression* inner = exp;
	for ( ; ; ) {
		if ( inner->mSymbolExpression ) {
			inner = inner->mSymbolExpression;
		}
		else {
			const PrototypeConstraints constraints = dynamic_cast<DesigntimeSymbolExpression*>(inner)->mConstraints;

			const Common::TypeDeclaration typeDeclaration(inner->getResultType(), constraints);
			mRepository->prepareType(typeDeclaration);

			type = Designtime::Parser::buildRuntimeConstraintTypename(
				typeDeclaration.mName,
				typeDeclaration.mConstraints
			);

			inner->mSymbolExpression = new DesigntimeSymbolExpression(RESERVED_WORD_CONSTRUCTOR, _void, PrototypeConstraints(), false);
			inner->mSymbolExpression->mSurroundingScope = mRepository->findBluePrintObject(type);

			if ( !inner->mSymbolExpression->mSurroundingScope ) {
				throw Common::Exceptions::UnknownIdentifier("unknown identifier '" + type + "'", token->position());
			}
			break;
		}
	}

	if ( !mRepository->findBluePrintObject(exp->getResultType()) ) {
		throw Common::Exceptions::UnknownIdentifier(exp->getResultType(), token->position());
	}

	return new NewExpression(type, process_method(exp, token));
}

/*
 * syntax:
 * print( <expression> );
 */
Statement* TreeGenerator::process_print(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new PrintStatement(start, exp);
}

/*
 * syntax:
 * return [<expression>];
 */
Statement* TreeGenerator::process_return(TokenIterator& token)
{
	const Token start = (*token);
	mControlFlow = Runtime::ControlFlow::Return;

	Node* exp = nullptr;
	std::string returnType = Designtime::VoidType::TYPENAME;

	if ( token->type() != Token::Type::SEMICOLON ) {
		exp = expression(token);
		returnType = dynamic_cast<Expression*>(exp)->getResultType();
	}

	if ( mMethod->QualifiedTypename() != returnType ) {
		throw Common::Exceptions::TypeMismatch("returned type '" + returnType + "' does not match declared return type '" + mMethod->QualifiedTypename() + "'", token->position());
	}

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new ReturnStatement(start, exp);
}

// syntax:
// { [<statements>] }
Statements* TreeGenerator::process_scope(TokenIterator& token, bool allowBreakAndContinue, bool needsControlStatement)
{
	TokenList scopeTokens;
	collectScopeTokens(token, scopeTokens);

	return generate(scopeTokens, allowBreakAndContinue, needsControlStatement);
}

Expression* TreeGenerator::process_subscript(TokenIterator& token, SymbolExpression* symbol)
{
	if ( !symbol ) {
		throw Common::Exceptions::InvalidSymbol(token->content(), token->position());
	}

	const std::string type = symbol->getResultType();

	Designtime::BluePrintObject* obj = mRepository->findBluePrintObject(type);
	if ( !obj ) {
		throw Common::Exceptions::UnknownIdentifier("unknown identifier '" + type + "'", token->position());
	}

	symbol->mSymbolExpression = new RuntimeSymbolExpression("operator[]", "", true, true, obj->isAtomicType());
	symbol->mSymbolExpression->mSurroundingScope = obj;

	const Token opToken(Token::Category::Operator, Token::Type::BRACKET_OPEN, "[", token->position(), false);
	ExpressionList params;

	do {
		// skip [ or ,
		++token;

		params.push_back(
			expression(token)
		);
	} while ( token->type() == Token::Type::COMMA );

	// skip ]
	++token;

	return process_method(symbol, opToken, params);
}

Node* TreeGenerator::process_statement(TokenIterator& token, bool allowBreakAndContinue)
{
	Node* node = nullptr;

	switch ( token->type() ) {
		case Token::Type::BRACKET_CURLY_OPEN:
			node = process_scope(token, allowBreakAndContinue);	// this opens a new scope
			++token;
			break;
		case Token::Type::IDENTIFIER: {
			auto tmp( token );

			if ( (++tmp)->category() == Token::Category::Assignment ) {
				node = process_assignment( token );
			}
			else {
				node = process_identifier( token );
			}
		} break;
		case Token::Type::KEYWORD:
			node = process_keyword(token);
			break;
		case Token::Type::PARENTHESIS_OPEN:
			node = expression(token);
			break;
		case Token::Type::SEMICOLON:
			++token;
			break;
		default:
			throw Designtime::Exceptions::SyntaxError("invalid token '" + token->content() + "' found", token->position());
	}

	return node;
}

/*
 * streval ( <expression> );
 */
Expression* TreeGenerator::process_streval(TokenIterator& token)
{
	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	return new StringEvalExpression(exp);
}

/*
 * syntax:
 * switch ( <expression> ) {
 *		[ case <expression>: { ... } ]
 *		[ default: { ... } ]
 * }
 */
Statement* TreeGenerator::process_switch(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	// evaluate switch-expression
	Node* switchExpression = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	expect(Token::Type::BRACKET_CURLY_OPEN, token);
	++token;

	CaseStatements caseStatements;
	Statements* defaultStatement = nullptr;

	// collect all case-blocks
	while ( token->type() != Token::Type::BRACKET_CURLY_CLOSE ) {
		if ( token->type() == Token::Type::KEYWORD && token->content() == KEYWORD_CASE ) {
			const Token startToken = (*token);

			// skip case-label
			++token;

			Node* caseExpression = expression(token);

			expect(Token::Type::COLON, token);
			++token;

			// process case-block tokens
			caseStatements.push_back(
				new CaseStatement(startToken, caseExpression, process_scope(token, true, true))
			);
		}
		else if ( token->type() == Token::Type::KEYWORD && token->content() == KEYWORD_DEFAULT ) {
			if ( defaultStatement ) {
				throw Designtime::Exceptions::SyntaxError("duplicate default entry for switch statement", token->position());
			}

			// skip default-label
			++token;

			expect(Token::Type::COLON, token);
			++token;

			// process default-block tokens
			defaultStatement = process_scope(token, true, true);
		}
		else {
			throw Designtime::Exceptions::SyntaxError("invalid token '" + token->content() + "' found", token->position());
		}

		expect(Token::Type::BRACKET_CURLY_CLOSE, token);
		++token;
	}

	// determine if we are using an enumeration expression
	const auto* enumExp = dynamic_cast<Expression*>(switchExpression);
	if ( enumExp ) {
		const Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(enumExp->getResultType());
		if ( !blueprint ) {
			// unknown result type of switch-expression
			throw Common::Exceptions::UnknownIdentifier(enumExp->getResultType(), start.position());
		}

		if ( blueprint->isEnumeration() && !defaultStatement ) {
			const size_t available = std::distance(blueprint->beginSymbols(), blueprint->endSymbols());
			const size_t used = caseStatements.size();

			if ( available > used ) {
				// no default statement is present, so all enumeration values should be used
				OSinfo("Consider using a default statement when not using all enumeration values in " + start.position().toString());
			}
			else  if ( available < used ) {
				// duplicate case statements have been used
				OSwarn("Duplicate case statements have been used in switch in " + start.position().toString());
			}
		}
	}

	expect(Token::Type::BRACKET_CURLY_CLOSE, token);
	++token;

	return new SwitchStatement(start, switchExpression, caseStatements, defaultStatement);
}

/*
 * syntax:
 * throw [<expression>];
 */
Statement* TreeGenerator::process_throw(TokenIterator& token)
{
	const Token start = (*token);
	mControlFlow = Runtime::ControlFlow::Throw;

	Node* exp = nullptr;

	if ( token->type() != Token::Type::SEMICOLON ) {
		exp = expression(token);

		if ( exp ) {
			mThrownExceptions.insert(dynamic_cast<Expression*>(exp)->getResultType());
		}
	}

	expect(Token::Type::SEMICOLON, token);
	++token;

	return new ThrowStatement(start, exp);
}

/*
 * syntax:
 * try { ... }
 * [ catch [ ( <expression> ) ] { ... } ]
 * [ finally { ... } ]
 */
Statement* TreeGenerator::process_try(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::BRACKET_CURLY_OPEN, token);

	const std::set<std::string> thrownExceptions = mThrownExceptions;
	mThrownExceptions.clear();

	// process try-block
	Statements* tryBlock = process_scope(token);

	auto tmp = lookahead(token);
	auto localEnd = getTokens().end();

	CatchStatements catchStatements;
	Statements* finallyBlock = nullptr;

	// collect all catch- and finally-blocks
	for ( ; ; ) {
		if ( tmp != localEnd && tmp->content() == KEYWORD_CATCH ) {
			const Token startToken = (*tmp);

			// skip catch-label
			++tmp;

			pushScope();	// push a new scope to allow reuse of the same exception instance name

			TypeDeclaration* typeDeclaration = nullptr;

			// parse exception type (if present)
			if ( tmp->type() == Token::Type::PARENTHESIS_OPEN ) {
				++tmp;

				// create new exception type instance
				typeDeclaration = process_type(tmp, Initialization::NotAllowed);

				mRepository->prepareType(Common::TypeDeclaration(typeDeclaration->mType, typeDeclaration->mConstraints));

				expect(Token::Type::PARENTHESIS_CLOSE, tmp);
				++tmp;

				// remove caught exception from list of not-caught exceptions
				mThrownExceptions.erase(typeDeclaration->mType);
			}
			else {
				// this is a catch block without an exception type (= a "catch all"-block), so we have to clear all exceptions
				mThrownExceptions.clear();
			}

			// TODO: prevent duplicate catch-blocks

			catchStatements.push_back(
				new CatchStatement(startToken, typeDeclaration, process_scope(tmp))
			);

			popScope();		// pop exception instance scope

			// set token to end of catch-block
			token = tmp;
		}
		else if ( tmp != localEnd && tmp->content() == KEYWORD_FINALLY ) {
			if ( finallyBlock ) {
				throw Designtime::Exceptions::SyntaxError("multiple finally blocks are not allowed");
			}

			++tmp;

			// parse finally-block
			finallyBlock = process_scope(tmp);

			// set token to end of finally-block
			token = tmp;
		}
		else {
			break;	// reached end of try-catch-finally-block
		}

		++tmp;
	}

	if ( catchStatements.empty() ) {
		// this is a try-block without catch statements (= a "no throw" try-block), so we have to clear all exceptions
		mThrownExceptions.clear();
	}

	// merge local thrown exceptions list with global list
	mThrownExceptions.insert(thrownExceptions.begin(), thrownExceptions.end());

	expect(Token::Type::BRACKET_CURLY_CLOSE, token);
	++token;

	return new TryStatement(start, tryBlock, catchStatements, finallyBlock);
}

/*
 * syntax:
 * <type> <identifier> [const|modify] [ref|val] [= <initialization>]
 */
TypeDeclaration* TreeGenerator::process_type(TokenIterator& token, Initialization::E initialization)
{
	const Token start = (*token);

	auto* lhs = dynamic_cast<DesigntimeSymbolExpression*>(resolve(token, getScope(), false, Visibility::Public));
	if ( !lhs ) {
		throw Common::Exceptions::InvalidSymbol(token->content(), token->position());
	}

	const std::string type = lhs->getResultType();
	const PrototypeConstraints constraints = lhs->mConstraints;

	mRepository->prepareType(Common::TypeDeclaration(type, constraints));

	// delete resolved symbol expression as it is not needed any more
	delete lhs;
	lhs = nullptr;

	expect(Token::Type::IDENTIFIER, token);

	const std::string name = token->content();
	++token;

	const Mutability::E mutability = Designtime::Parser::parseMutability(token, Mutability::Modify);
	if ( mutability == Mutability::Unknown ) {
		throw Designtime::Exceptions::SyntaxError("invalid mutability set for '" + name + "'", token->position());
	}

	Runtime::Object* object = mRepository->createInstance(type, name, constraints, Repository::InitilizationType::AllowAbstract);
	object->setMutability(mutability);

	getScope()->define(name, object);

	// non-atomic types are references by default
	const AccessMode::E accessMode = Designtime::Parser::parseAccessMode(token, object->isAtomicType() ? AccessMode::ByValue : AccessMode::ByReference);

	Expression* assignmentExp = nullptr;

	if ( token->type() == Token::Type::ASSIGN ) {
		if ( initialization != Initialization::Allowed ) {
			// type declaration without initialization has been requested
			throw Common::Exceptions::NotSupported("initialization is not allowed here", token->position());
		}

		const Token operation(*token);

		assignmentExp = dynamic_cast<Expression*>( expression( ++token ) );

		resolveType( token, object->QualifiedTypename(), operation, assignmentExp->getResultType() );
	}
	else if ( initialization == Initialization::Required ) {
		// initialization is required (probably because type inference is used) but no initialization sequence found
		throw Common::Exceptions::NotSupported("initialization required here", token->position());
	}
	else if ( initialization >= Initialization::Allowed &&
			  accessMode == AccessMode::ByReference &&
			  object->isAtomicType() ) {
		// atomic reference without initialization found
		throw Common::Exceptions::NotSupported("atomic references need to be initialized", token->position());
	}

	return new TypeDeclaration(start, type, constraints, name, mutability == Mutability::Const, accessMode == AccessMode::ByReference, assignmentExp);
}

/*
 * typeid ( <expression> );
 */
Expression* TreeGenerator::process_typeid(TokenIterator& token)
{
	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	return new TypeidExpression(exp);
}

/*
 * syntax:
 * var <identifier> [const|modify] [ref|val] = <expression>;
 */
TypeDeclaration* TreeGenerator::process_var(TokenIterator& token)
{
	const Token start = (*token);
	const std::string name = token->content();

	expect(Token::Type::IDENTIFIER, token);
	++token;

	const Mutability::E mutability = Designtime::Parser::parseMutability(token, Mutability::Modify);
	if ( mutability == Mutability::Unknown ) {
		throw Designtime::Exceptions::SyntaxError("invalid mutability set for '" + name + "'", token->position());
	}

	const AccessMode::E accessMode = Designtime::Parser::parseAccessMode(token, AccessMode::ByValue);

	expect(Token::Type::ASSIGN, token);
	++token;

	auto* rhs = dynamic_cast<Expression*>(expression(token));

	if ( mutability == Mutability::Modify && rhs->isInnerConst() && !isAtomicType(rhs->getResultType()) ) {
		throw Common::Exceptions::ConstCorrectnessViolated("tried to assign const type '" + rhs->getResultType() + "' to non-const symbol '" + name + "'", token->position());
	}

	Runtime::Object* object = mRepository->createInstance(rhs->getResultType(), name, PrototypeConstraints(), Repository::InitilizationType::AllowAbstract);
	object->setMutability(mutability);
	object->setIsReference(accessMode == AccessMode::ByReference);

	getScope()->define(name, object);

	// this could easily be changed to return a TypeDeclaration statement, which would be a little faster but during debugging the wrong statement would be shown
	return new TypeInference(start, rhs->getResultType(), PrototypeConstraints(), name, mutability == Mutability::Const, accessMode == AccessMode::ByReference, rhs);
}

/*
 * syntax:
 * while ( <condition> ) { ... }
 */
Statement* TreeGenerator::process_while(TokenIterator& token)
{
	const Token start = (*token);

	expect(Token::Type::PARENTHESIS_OPEN, token);
	++token;

	Node* exp = expression(token);

	if ( dynamic_cast<AssignmentExpression*>(exp) ) {
		OSwarn("Detected assignment expression that is used as conditional expression in " + token->position().toString());
	}

	expect(Token::Type::PARENTHESIS_CLOSE, token);
	++token;

	return new WhileStatement(start, exp, process_statement(token, true));
}

void TreeGenerator::pushScope(IScope* scope, bool allowBreakAndContinue)
{
	const bool allowDelete = !scope;

	if ( !scope ) {
		scope = new SymbolScope(mStackFrame->getScope());
	}

	mStackFrame->pushScope(scope, allowDelete, allowBreakAndContinue || mStackFrame->allowBreakAndContinue());
}

std::list<MethodSymbol*> TreeGenerator::provideSimilarMethods(const SymbolExpression* symbol)
{
	if ( !symbol ) {
		throw Common::Exceptions::InvalidSymbol("invalid symbol provided");
	}

	std::list<MethodSymbol*> result;

	const SymbolExpression* inner = symbol;
	for ( ; ; ) {
		if ( inner->mSymbolExpression && inner->mSymbolExpression->mSurroundingScope ) {
			inner = inner->mSymbolExpression;
			continue;
		}

		break;
	}

	const MethodScope* scope = getMethodScope(inner->mSurroundingScope);
	if ( !scope ) {
		throw Designtime::Exceptions::DesigntimeException("invalid scope");
	}

	for ( auto methodIt = scope->beginMethods(); methodIt != scope->endMethods(); ++methodIt ) {
		if ( (*methodIt)->getName() == symbol->innerName() ) {
			result.emplace_back( *methodIt );
		}
	}

	return result;
}

void TreeGenerator::pushTokens(const TokenList& tokens)
{
	mStackFrame->pushTokens(tokens);
}

SymbolExpression* TreeGenerator::resolve(TokenIterator& token, IScope* base, bool onlyCurrentScope, Visibility::E visibility) const
{
	if ( !base ) {
		throw Designtime::Exceptions::DesigntimeException("invalid base scope", token->position());
	}

	const std::string name = token->content();
	IScope* scope = nullptr;
	SymbolExpression* symbol = nullptr;
	std::string type;

	// retrieve symbol for token from base scope
	Symbol* result = base->resolve(name, onlyCurrentScope, !onlyCurrentScope ? Visibility::Private : visibility);
	if ( !result ) {
		return nullptr;
	}

	++token;

	// set scope & type according to symbol type
	switch ( result->getSymbolType() ) {
		case Symbol::IType::BluePrintObjectSymbol: {
			auto* bpo = dynamic_cast<Designtime::BluePrintObject*>(result);

			type = bpo->QualifiedTypename();

			Designtime::BluePrintObject* blueprint = mRepository->findBluePrintObject(type);
			if ( !blueprint ) {
				throw Common::Exceptions::UnknownIdentifier("'" + type + "' not found", token->position());
			}

			PrototypeConstraints constraints;
			if ( blueprint->isPrototype() ) {
				constraints = blueprint->getPrototypeConstraints().buildRawConstraints(
					Designtime::Parser::collectRuntimePrototypeConstraints(token)
				);
			}

			scope = blueprint;

			symbol = new DesigntimeSymbolExpression(name, type, constraints, blueprint->isAtomicType());
			//symbol = new DesigntimeSymbolExpression(name, type, constraints, bpo->isConst(), bpo->isMember(), blueprint->isAtomicType());
		} break;
		case Symbol::IType::NamespaceSymbol: {
			auto* space = dynamic_cast<Common::Namespace*>(result);

			scope = space;
			type = space->QualifiedTypename();

			symbol = new DesigntimeSymbolExpression(name, type, PrototypeConstraints(), true);
		} break;
		case Symbol::IType::ObjectSymbol: {
			auto* object = dynamic_cast<Runtime::Object*>(result);

/*	this does not work because it also is true for valid static fields
			if ( dynamic_cast<Designtime::BluePrintObject*>(base) && !object->isMember() ) {
				throw Common::Exceptions::StaticException("cannot access static instance '" + object->getName() + "' from within runtime instance", token->position());
			}
*/

			// set scope according to result type
			scope = object->isAtomicType() ? nullptr : object->getBluePrint();
			type = object->QualifiedTypename();

			symbol = new RuntimeSymbolExpression(name, type, object->isConst(), object->isMember(), object->isAtomicType());
		} break;
		case Symbol::IType::MethodSymbol: {
			// don't set the result type yet because we first have to determine which method should get executed in case overloaded methods
			// are present; this will be done in a later step (during method resolution)

			symbol = new RuntimeSymbolExpression(name, type, false, false, false);
		} break;
	}

	if ( token->type() == Token::Type::OPERATOR_SCOPE ) {
		if ( name == IDENTIFIER_BASE ) {
			visibility = Visibility::Protected;		// this allows us to access protected and public members/methods of our base class
		}
		else if ( name == IDENTIFIER_THIS ) {
			visibility = Visibility::Private;		// this allows us full access to our owners class' members/methods
		}
		else if ( mThis && dynamic_cast<Runtime::Object*>(result)
			   && mThis == dynamic_cast<Runtime::Object*>(result)->getBluePrint() ) {
			visibility = Visibility::Private;		// this allows us full access to our owners class' members/methods
		}

		symbol->mSymbolExpression = resolve(++token, scope, true, visibility);

		if ( !symbol->mSymbolExpression ) {
			// exceptions are not allowed here so we have to return nullptr (without leaving memleaks)
			delete symbol;

			return nullptr;
		}
	}
	symbol->mSurroundingScope = base;

	return symbol;
}

MethodSymbol* TreeGenerator::resolveMethod(const SymbolExpression* symbol, const ParameterList& params, Visibility::E visibility)
{
	if ( !symbol ) {
		throw Common::Exceptions::InvalidSymbol("invalid symbol provided");
	}

	bool onlyCurrentScope = false;

	const SymbolExpression* inner = symbol;
	for ( ; ; ) {
		if ( inner->mSymbolExpression && inner->mSymbolExpression->mSurroundingScope ) {
			onlyCurrentScope = true;

			inner = inner->mSymbolExpression;
			continue;
		}

		break;
	}

	const MethodScope* scope = getMethodScope(inner->mSurroundingScope);
	if ( !scope ) {
		throw Designtime::Exceptions::DesigntimeException("invalid scope");
	}

	return scope->resolveMethod(inner->mName, params, onlyCurrentScope, visibility);
}

std::string TreeGenerator::resolveType(TokenIterator& token, Node* left, const Token& operation, Node* right) const
{
	auto* l = dynamic_cast<Expression*>(left);
	if ( !l ) {
		throw Designtime::Exceptions::SyntaxError("invalid left expression");
	}

	std::string leftType = l->getResultType();
	if ( dynamic_cast<DesigntimeSymbolExpression*>(l) ) {
		leftType = Designtime::Parser::buildRuntimeConstraintTypename(leftType, dynamic_cast<DesigntimeSymbolExpression*>(l)->mConstraints);
	}

	auto* r = dynamic_cast<Expression*>(right);
	if ( !r ) {
		throw Designtime::Exceptions::SyntaxError("invalid right expression");
	}

	std::string rightType = r->getResultType();
	if ( dynamic_cast<DesigntimeSymbolExpression*>(r) ) {
		rightType = Designtime::Parser::buildRuntimeConstraintTypename(rightType, dynamic_cast<DesigntimeSymbolExpression*>(r)->mConstraints);
	}

	return resolveType(token, leftType, operation, rightType);
}

std::string TreeGenerator::resolveType(const TokenIterator& token, const std::string& left, const Token& operation, const std::string& right) const
{
	try {
		return mRepository->getType(left, operation, right);
	}
	catch ( Common::Exceptions::UnknownIdentifier& ) {
		throw Common::Exceptions::UnknownIdentifier("unknown type '" + left + "' detected during type check", token->position());
	}
	catch ( Common::Exceptions::UnknownOperation& ) {
		throw Common::Exceptions::UnknownOperation("unknown operation " + operation.content() + " detected for type '" + left + "' during type check", token->position());
	}
	catch ( Common::Exceptions::TypeMismatch& ) {
		throw Common::Exceptions::TypeMismatch(left + " " + operation.content() + " " + right, token->position());
	}

	//return "";	// unreachable code
}

SymbolExpression* TreeGenerator::resolveWithExceptions(TokenIterator& token, IScope* base) const
{
    SymbolExpression* exp = resolve(token, base, false, Visibility::Public);
    if ( !exp ) {
        throw Common::Exceptions::InvalidSymbol(token->content(), token->position());
    }

    return exp;
}

SymbolExpression* TreeGenerator::resolveWithThis(TokenIterator& token, IScope* base) const
{
    if ( mThis ) {
        // every class-method has a "this" local that points to the object's blueprint
        // resolve symbol by using the "this" identifier (without exceptions so that we can try to resolve another time)
        SymbolExpression* exp = resolve(token, mThis, true, Visibility::Private);
        if ( exp ) {
            // insert "this" symbol as "parent" of our recently resolved symbol
            SymbolExpression* symbol = new RuntimeSymbolExpression(IDENTIFIER_THIS, mThis->QualifiedTypename(), mMethod->isConstMethod(), true, false);
            symbol->mSymbolExpression = exp;

            return symbol;
        }
    }

    return resolveWithExceptions(token, base);
}


}
}
