"""Recursive descent parser for the Jack language.

Modeled on the Wikipedia PL/0 example: the same four primitives
(peeksym, consumesym, accept, expect) and one function per grammar rule.
Like that example, this is a recognizer: it accepts a valid program
silently and raises SyntaxError at the first error.

Each grammar rule is written in a comment above the function that parses it.
"""
import sys
from myTokenizer import tokenizer, tokenType

# Token kinds for tokens that are not keywords or symbols. Keywords and
# symbols are their own kind, so the parser can say accept("let") or
# accept("{"), just as the C example says accept(ifsym) or accept(lparen).
IDENT = "identifier"
NUMBER = "integerConstant"
STRING = "stringConstant"
EOF = "EOF"

OPS = {"+", "-", "*", "/", "&", "|", "<", ">", "="}
UNARY_OPS = {"-", "~"}
KEYWORD_CONSTANTS = {"true", "false", "null", "this"}
PRIMITIVE_TYPES = {"int", "char", "boolean"}
STATEMENT_STARTS = {"let", "if", "while", "do", "return"}


def symOf(token):
    kind = tokenType(token)
    if kind in ("keyword", "symbol"):
        return token
    return kind


class Parser:
    def __init__(self, tokens):
        self.tokens = tokens
        self.syms = [symOf(t) for t in tokens]   # reports bad tokens up front
        self.pos = 0

    # ---- The four primitives from the Wikipedia example ----

    def peeksym(self):
        if self.pos < len(self.syms):
            return self.syms[self.pos]
        return EOF

    def consumesym(self):
        self.pos += 1

    def accept(self, s):
        if self.peeksym() == s:
            self.consumesym()
            return True
        return False

    def expect(self, s):
        if self.accept(s):
            return True
        self.error("expect: expected " + repr(s))

    def error(self, msg):
        if self.pos < len(self.tokens):
            found = repr(self.tokens[self.pos])
        else:
            found = "end of input"
        raise SyntaxError(f"{msg}, found {found} at token {self.pos}")

    # ---- Program structure ----

    # program: class EOF
    def program(self):
        self.classDec()
        self.expect(EOF)

    # class: 'class' className '{' classVarDec* subroutineDec* '}'
    def classDec(self):
        self.expect("class")
        self.expect(IDENT)
        self.expect("{")
        while self.peeksym() in ("static", "field"):
            self.classVarDec()
        while self.peeksym() in ("constructor", "function", "method"):
            self.subroutineDec()
        self.expect("}")

    # classVarDec: ('static' | 'field') type varName (',' varName)* ';'
    def classVarDec(self):
        self.consumesym()                  # 'static' or 'field'
        self.type()
        self.expect(IDENT)
        while self.accept(","):
            self.expect(IDENT)
        self.expect(";")

    # type: 'int' | 'char' | 'boolean' | className
    def type(self):
        if self.peeksym() in PRIMITIVE_TYPES or self.peeksym() == IDENT:
            self.consumesym()
        else:
            self.error("type: expected int, char, boolean, or a class name")

    # subroutineDec: ('constructor' | 'function' | 'method')
    #                ('void' | type) subroutineName '(' parameterList ')'
    #                subroutineBody
    def subroutineDec(self):
        self.consumesym()                  # constructor, function, or method
        if not self.accept("void"):
            self.type()
        self.expect(IDENT)
        self.expect("(")
        self.parameterList()
        self.expect(")")
        self.subroutineBody()

    # parameterList: ((type varName) (',' type varName)*)?
    def parameterList(self):
        if self.peeksym() == ")":
            return
        self.type()
        self.expect(IDENT)
        while self.accept(","):
            self.type()
            self.expect(IDENT)

    # subroutineBody: '{' varDec* statements '}'
    def subroutineBody(self):
        self.expect("{")
        while self.peeksym() == "var":
            self.varDec()
        self.statements()
        self.expect("}")

    # varDec: 'var' type varName (',' varName)* ';'
    def varDec(self):
        self.expect("var")
        self.type()
        self.expect(IDENT)
        while self.accept(","):
            self.expect(IDENT)
        self.expect(";")

    # ---- Statements ----

    # statements: statement*
    def statements(self):
        while self.peeksym() in STATEMENT_STARTS:
            self.statement()

    # statement: letStatement | ifStatement | whileStatement
    #          | doStatement | returnStatement
    def statement(self):
        # letStatement: 'let' varName ('[' expression ']')? '=' expression ';'
        if self.accept("let"):
            self.expect(IDENT)
            if self.accept("["):
                self.expression()
                self.expect("]")
            self.expect("=")
            self.expression()
            self.expect(";")
        # ifStatement: 'if' '(' expression ')' '{' statements '}'
        #              ('else' '{' statements '}')?
        elif self.accept("if"):
            self.expect("(")
            self.expression()
            self.expect(")")
            self.expect("{")
            self.statements()
            self.expect("}")
            if self.accept("else"):
                self.expect("{")
                self.statements()
                self.expect("}")
        # whileStatement: 'while' '(' expression ')' '{' statements '}'
        elif self.accept("while"):
            self.expect("(")
            self.expression()
            self.expect(")")
            self.expect("{")
            self.statements()
            self.expect("}")
        # doStatement: 'do' subroutineCall ';'
        elif self.accept("do"):
            self.expect(IDENT)
            self.subroutineCallRest()
            self.expect(";")
        # returnStatement: 'return' expression? ';'
        elif self.accept("return"):
            if self.peeksym() != ";":
                self.expression()
            self.expect(";")
        else:
            self.error("statement: syntax error")

    # ---- Expressions ----

    # expression: term (op term)*
    # Jack has no operator precedence, so there is a single level here
    # rather than the expression/term/factor levels of the PL/0 example.
    def expression(self):
        self.term()
        while self.peeksym() in OPS:
            self.consumesym()
            self.term()

    # term: integerConstant | stringConstant | keywordConstant
    #     | varName | varName '[' expression ']' | subroutineCall
    #     | '(' expression ')' | unaryOp term
    def term(self):
        if self.accept(NUMBER) or self.accept(STRING):
            return
        if self.peeksym() in KEYWORD_CONSTANTS:
            self.consumesym()
        elif self.accept(IDENT):
            # After the identifier, one more token decides the alternative,
            # so the grammar stays LL(1) once the name is consumed.
            if self.accept("["):
                self.expression()
                self.expect("]")
            elif self.peeksym() in ("(", "."):
                self.subroutineCallRest()
            # otherwise it is a plain varName
        elif self.accept("("):
            self.expression()
            self.expect(")")
        elif self.peeksym() in UNARY_OPS:
            self.consumesym()
            self.term()
        else:
            self.error("term: syntax error")

    # subroutineCall: subroutineName '(' expressionList ')'
    #               | (className | varName) '.' subroutineName
    #                 '(' expressionList ')'
    # The caller has already consumed the first identifier.
    def subroutineCallRest(self):
        if self.accept("."):
            self.expect(IDENT)
        self.expect("(")
        self.expressionList()
        self.expect(")")

    # expressionList: (expression (',' expression)*)?
    def expressionList(self):
        if self.peeksym() == ")":
            return
        self.expression()
        while self.accept(","):
            self.expression()


def parse(text):
    """Parse a complete Jack class. Raises SyntaxError if it is invalid."""
    Parser(tokenizer(text)).program()


SAMPLE = """
// Sample Jack class
class Main {
    static int count;
    field Array a, b;

    /* Entry point */
    function void main() {
        var int i, sum;
        var String s;
        let s = "Hello";
        let i = 0;
        let sum = 0;
        while (i < 10) {
            let a[i] = i * 2;
            let sum = sum + a[i];
            let i = i + 1;
        }
        if (~(sum = 0)) {
            do Output.printInt(sum);
        } else {
            do Output.printString(s);
        }
        do helper(-1, (sum + 2) / 3, true);
        return;
    }

    method int helper(int x, int y, boolean z) {
        return x + y;
    }
}
"""

if __name__ == "__main__":
    if len(sys.argv) > 1:
        with open(sys.argv[1]) as f:
            source = f.read()
    else:
        source = SAMPLE
    try:
        parse(source)
        print("Parsed successfully")
    except SyntaxError as e:
        print("Syntax error:", e)
        sys.exit(1)
