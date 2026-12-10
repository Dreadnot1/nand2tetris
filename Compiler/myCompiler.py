"""Jack compiler: code generation (nand2tetris Project 11).

This is the recursive descent parser from myParser.py with code generation
added. Every grammar method has the same name as in myParser.py, so the two
files can be read side by side. The only new work in each method is the
writer.write...() calls.

Suggested order for tracing through it:
  1. SymbolTable   - remembers each variable's type, kind, and index
  2. VMWriter      - collects VM commands, one line at a time
  3. CompilationEngine
       - primitives: accept / expect now RETURN the token they consume
       - declarations fill the symbol table (classVarDec, parameterList, varDec)
       - subroutineDec / subroutineBody write the function header
       - statements, then expressions and terms
  4. compileFile / main at the bottom

Above each grammar method is the grammar rule and the VM code it produces.
In those templates, <e> means "the code generated for expression e".

Usage:
    python3 myCompiler.py Foo.jack       writes Foo.vm
    python3 myCompiler.py SomeFolder     writes a .vm for every .jack file
"""
import os
import sys
from myTokenizer import tokenizer
from myParser import Parser, IDENT, NUMBER, STRING, EOF, OPS, PRIMITIVE_TYPES, STATEMENT_STARTS


# ---------------------------------------------------------------------------
# 1. Symbol table
# ---------------------------------------------------------------------------

# Where each kind of variable lives in the VM's memory segments.
KIND_TO_SEGMENT = {
    "static":   "static",
    "field":    "this",
    "argument": "argument",
    "local":    "local",
}


class SymbolTable:
    """Two scopes: class (static, field) and subroutine (argument, local).

    Each entry is name -> (type, kind, index). Indexes count up separately
    for each kind, starting at 0, so the 2nd local is 'local 1'.
    """

    def __init__(self):
        self.classScope = {}
        self.subroutineScope = {}
        self.counts = {"static": 0, "field": 0, "argument": 0, "local": 0}

    def startSubroutine(self):
        """Forget the previous subroutine's arguments and locals."""
        self.subroutineScope = {}
        self.counts["argument"] = 0
        self.counts["local"] = 0

    def define(self, name, type, kind):
        index = self.counts[kind]
        self.counts[kind] += 1
        if kind in ("static", "field"):
            self.classScope[name] = (type, kind, index)
        else:
            self.subroutineScope[name] = (type, kind, index)

    def varCount(self, kind):
        return self.counts[kind]

    def lookup(self, name):
        """Subroutine scope first, so a local can hide a field of the same name."""
        if name in self.subroutineScope:
            return self.subroutineScope[name]
        return self.classScope.get(name)      # None if not defined

    def typeOf(self, name):
        return self.lookup(name)[0]

    def kindOf(self, name):
        return self.lookup(name)[1]

    def indexOf(self, name):
        return self.lookup(name)[2]


# ---------------------------------------------------------------------------
# 2. VM writer
# ---------------------------------------------------------------------------

class VMWriter:
    """Collects VM commands in a list. Each method writes one command."""

    def __init__(self):
        self.lines = []

    def writePush(self, segment, index):
        self.lines.append(f"push {segment} {index}")

    def writePop(self, segment, index):
        self.lines.append(f"pop {segment} {index}")

    def writeArithmetic(self, command):      # add, sub, neg, eq, gt, lt, and, or, not
        self.lines.append(command)

    def writeLabel(self, label):
        self.lines.append(f"label {label}")

    def writeGoto(self, label):
        self.lines.append(f"goto {label}")

    def writeIf(self, label):
        self.lines.append(f"if-goto {label}")

    def writeCall(self, name, nArgs):
        self.lines.append(f"call {name} {nArgs}")

    def writeFunction(self, name, nLocals):
        self.lines.append(f"function {name} {nLocals}")

    def writeReturn(self):
        self.lines.append("return")

    def output(self):
        return "\n".join(self.lines) + "\n"


# ---------------------------------------------------------------------------
# 3. Compilation engine
# ---------------------------------------------------------------------------

# Binary operators: Jack symbol -> VM command.
# * and / have no VM command, so they become calls to the OS Math class.
OP_TO_VM = {
    "+": "add",
    "-": "sub",
    "&": "and",
    "|": "or",
    "<": "lt",
    ">": "gt",
    "=": "eq",
    "*": "call Math.multiply 2",
    "/": "call Math.divide 2",
}


class CompilationEngine(Parser):
    """The parser from myParser.py, with code generation added.

    peeksym(), consumesym() and error() come unchanged from Parser.
    """

    def __init__(self, tokens):
        super().__init__(tokens)
        self.symbols = SymbolTable()
        self.writer = VMWriter()
        self.className = None
        self.labelCount = 0

    # ---- Primitives ----
    # Same as in myParser.py, except that they return the token text instead
    # of True, so the compiler can see names and values. A token is a
    # non-empty string, so 'if self.accept(...)' works exactly as before.

    def accept(self, s):
        if self.peeksym() == s:
            token = self.tokens[self.pos]
            self.consumesym()
            return token
        return None

    def expect(self, s):
        token = self.accept(s)
        if token is None:
            self.error("expect: expected " + repr(s))
        return token

    def advance(self):
        """Consume whatever token is next and return it."""
        token = self.tokens[self.pos]
        self.consumesym()
        return token

    def newLabel(self, prefix):
        """A label that is unique within this class, e.g. WHILE_TOP3."""
        label = f"{prefix}{self.labelCount}"
        self.labelCount += 1
        return label

    # ---- Variables ----

    def pushVariable(self, name):
        entry = self.symbols.lookup(name)
        if entry is None:
            raise SyntaxError("Undefined variable: " + name)
        type, kind, index = entry
        self.writer.writePush(KIND_TO_SEGMENT[kind], index)

    def popVariable(self, name):
        entry = self.symbols.lookup(name)
        if entry is None:
            raise SyntaxError("Undefined variable: " + name)
        type, kind, index = entry
        self.writer.writePop(KIND_TO_SEGMENT[kind], index)

    # ---- Program structure ----

    # program: class EOF
    def program(self):
        self.classDec()
        if self.peeksym() != EOF:              # there is no EOF token to accept
            self.error("program: expected end of file after the class")
        return self.writer.output()

    # class: 'class' className '{' classVarDec* subroutineDec* '}'
    #
    # A class writes no code of its own; it just remembers its name so
    # subroutines can be called ClassName.subroutineName.
    def classDec(self):
        self.expect("class")
        self.className = self.expect(IDENT)
        self.expect("{")
        while self.peeksym() in ("static", "field"):
            self.classVarDec()
        while self.peeksym() in ("constructor", "function", "method"):
            self.subroutineDec()
        self.expect("}")

    # classVarDec: ('static' | 'field') type varName (',' varName)* ';'
    #
    # No code. Each name goes into the class scope of the symbol table.
    def classVarDec(self):
        kind = self.advance()                      # 'static' or 'field'
        type = self.type()
        self.symbols.define(self.expect(IDENT), type, kind)
        while self.accept(","):
            self.symbols.define(self.expect(IDENT), type, kind)
        self.expect(";")

    # type: 'int' | 'char' | 'boolean' | className
    def type(self):
        if self.peeksym() in PRIMITIVE_TYPES or self.peeksym() == IDENT:
            return self.advance()
        self.error("type: expected int, char, boolean, or a class name")

    # subroutineDec: ('constructor' | 'function' | 'method')
    #                ('void' | type) subroutineName '(' parameterList ')'
    #                subroutineBody
    #
    # A method is secretly passed the object it was called on as its first
    # argument, so 'this' takes argument 0 and the real parameters start at 1.
    def subroutineDec(self):
        kind = self.advance()                      # constructor, function, or method
        if not self.accept("void"):
            self.type()
        name = self.expect(IDENT)

        self.symbols.startSubroutine()
        if kind == "method":
            self.symbols.define("this", self.className, "argument")

        self.expect("(")
        self.parameterList()
        self.expect(")")
        self.subroutineBody(kind, name)

    # parameterList: ((type varName) (',' type varName)*)?
    #
    # No code. Each parameter goes into the subroutine scope as an argument.
    def parameterList(self):
        if self.peeksym() == ")":
            return
        type = self.type()
        self.symbols.define(self.expect(IDENT), type, "argument")
        while self.accept(","):
            type = self.type()
            self.symbols.define(self.expect(IDENT), type, "argument")

    # subroutineBody: '{' varDec* statements '}'
    #
    #   function ClassName.name nLocals
    #   (constructor only)          (method only)
    #   push constant nFields       push argument 0
    #   call Memory.alloc 1         pop pointer 0
    #   pop pointer 0
    #   <statements>
    #
    # The function line needs the number of locals, so it can only be
    # written after all the varDecs have been read.
    def subroutineBody(self, kind, name):
        self.expect("{")
        while self.peeksym() == "var":
            self.varDec()

        nLocals = self.symbols.varCount("local")
        self.writer.writeFunction(f"{self.className}.{name}", nLocals)

        if kind == "constructor":
            # Get memory for the new object and point THIS at it.
            self.writer.writePush("constant", self.symbols.varCount("field"))
            self.writer.writeCall("Memory.alloc", 1)
            self.writer.writePop("pointer", 0)
        elif kind == "method":
            # Point THIS at the object the method was called on.
            self.writer.writePush("argument", 0)
            self.writer.writePop("pointer", 0)

        self.statements()
        self.expect("}")

    # varDec: 'var' type varName (',' varName)* ';'
    #
    # No code. Each name goes into the subroutine scope as a local.
    def varDec(self):
        self.expect("var")
        type = self.type()
        self.symbols.define(self.expect(IDENT), type, "local")
        while self.accept(","):
            self.symbols.define(self.expect(IDENT), type, "local")
        self.expect(";")

    # ---- Statements ----

    # statements: statement*
    def statements(self):
        while self.peeksym() in STATEMENT_STARTS:
            self.statement()

    # statement: letStatement | ifStatement | whileStatement
    #          | doStatement | returnStatement
    def statement(self):
        if self.peeksym() == "let":
            self.letStatement()
        elif self.peeksym() == "if":
            self.ifStatement()
        elif self.peeksym() == "while":
            self.whileStatement()
        elif self.peeksym() == "do":
            self.doStatement()
        elif self.peeksym() == "return":
            self.returnStatement()
        else:
            self.error("statement: syntax error")

    # letStatement: 'let' varName ('[' expression ']')? '=' expression ';'
    #
    #   let x = e;          let a[i] = e;
    #   ----------          -------------
    #   <e>                 push a
    #   pop x               <i>
    #                       add            (address of a[i] is now on the stack)
    #                       <e>
    #                       pop temp 0     (save the value)
    #                       pop pointer 1  (THAT = address of a[i])
    #                       push temp 0
    #                       pop that 0     (a[i] = value)
    #
    # For a[i], the value is computed before THAT is set, because e
    # might use arrays itself and change THAT.
    def letStatement(self):
        self.expect("let")
        name = self.expect(IDENT)
        if self.accept("["):
            self.pushVariable(name)
            self.expression()
            self.expect("]")
            self.writer.writeArithmetic("add")
            self.expect("=")
            self.expression()
            self.expect(";")
            self.writer.writePop("temp", 0)
            self.writer.writePop("pointer", 1)
            self.writer.writePush("temp", 0)
            self.writer.writePop("that", 0)
        else:
            self.expect("=")
            self.expression()
            self.expect(";")
            self.popVariable(name)

    # ifStatement: 'if' '(' expression ')' '{' statements '}'
    #              ('else' '{' statements '}')?
    #
    #   <cond>
    #   not
    #   if-goto IF_ELSE      (condition false: skip the 'then' part)
    #   <then statements>
    #   goto IF_END
    #   label IF_ELSE
    #   <else statements>    (empty if there is no else)
    #   label IF_END
    def ifStatement(self):
        elseLabel = self.newLabel("IF_ELSE")
        endLabel = self.newLabel("IF_END")

        self.expect("if")
        self.expect("(")
        self.expression()
        self.expect(")")
        self.writer.writeArithmetic("not")
        self.writer.writeIf(elseLabel)

        self.expect("{")
        self.statements()
        self.expect("}")
        self.writer.writeGoto(endLabel)

        self.writer.writeLabel(elseLabel)
        if self.accept("else"):
            self.expect("{")
            self.statements()
            self.expect("}")
        self.writer.writeLabel(endLabel)

    # whileStatement: 'while' '(' expression ')' '{' statements '}'
    #
    #   label WHILE_TOP
    #   <cond>
    #   not
    #   if-goto WHILE_END    (condition false: leave the loop)
    #   <statements>
    #   goto WHILE_TOP
    #   label WHILE_END
    def whileStatement(self):
        topLabel = self.newLabel("WHILE_TOP")
        endLabel = self.newLabel("WHILE_END")

        self.expect("while")
        self.writer.writeLabel(topLabel)
        self.expect("(")
        self.expression()
        self.expect(")")
        self.writer.writeArithmetic("not")
        self.writer.writeIf(endLabel)

        self.expect("{")
        self.statements()
        self.expect("}")
        self.writer.writeGoto(topLabel)
        self.writer.writeLabel(endLabel)

    # doStatement: 'do' subroutineCall ';'
    #
    #   <call>
    #   pop temp 0           (every call returns a value; do throws it away)
    def doStatement(self):
        self.expect("do")
        name = self.expect(IDENT)
        self.subroutineCallRest(name)
        self.expect(";")
        self.writer.writePop("temp", 0)

    # returnStatement: 'return' expression? ';'
    #
    #   return e;       return;
    #   ---------       -------
    #   <e>             push constant 0   (void functions still return a value)
    #   return          return
    def returnStatement(self):
        self.expect("return")
        if self.peeksym() != ";":
            self.expression()
        else:
            self.writer.writePush("constant", 0)
        self.expect(";")
        self.writer.writeReturn()

    # ---- Expressions ----

    # expression: term (op term)*
    #
    #   a + b * c   (Jack has no precedence: this means (a + b) * c)
    #   ---------
    #   <a>
    #   <b>
    #   add
    #   <c>
    #   call Math.multiply 2
    #
    # Each operator is written after its right-hand term, which gives
    # left-to-right evaluation.
    def expression(self):
        self.term()
        while self.peeksym() in OPS:
            op = self.advance()
            self.term()
            self.writer.writeArithmetic(OP_TO_VM[op])

    # term: integerConstant | stringConstant | keywordConstant
    #     | varName | varName '[' expression ']' | subroutineCall
    #     | '(' expression ')' | unaryOp term
    def term(self):
        # 17  ->  push constant 17
        number = self.accept(NUMBER)
        if number:
            self.writer.writePush("constant", int(number))
            return

        # "Hi"  ->  push constant 2
        #           call String.new 1
        #           push constant 72      ('H')
        #           call String.appendChar 2
        #           push constant 105     ('i')
        #           call String.appendChar 2
        string = self.accept(STRING)
        if string:
            text = string[1:-1]                    # strip the quotes
            self.writer.writePush("constant", len(text))
            self.writer.writeCall("String.new", 1)
            for c in text:
                self.writer.writePush("constant", ord(c))
                self.writer.writeCall("String.appendChar", 2)
            return

        # true  ->  push constant 0, not   (true is -1: all bits set)
        # false, null  ->  push constant 0
        # this  ->  push pointer 0
        if self.accept("true"):
            self.writer.writePush("constant", 0)
            self.writer.writeArithmetic("not")
        elif self.accept("false") or self.accept("null"):
            self.writer.writePush("constant", 0)
        elif self.accept("this"):
            self.writer.writePush("pointer", 0)

        elif self.peeksym() == IDENT:
            name = self.advance()
            # a[i]  ->  push a
            #           <i>
            #           add
            #           pop pointer 1   (THAT = address of a[i])
            #           push that 0
            if self.accept("["):
                self.pushVariable(name)
                self.expression()
                self.expect("]")
                self.writer.writeArithmetic("add")
                self.writer.writePop("pointer", 1)
                self.writer.writePush("that", 0)
            elif self.peeksym() in ("(", "."):
                self.subroutineCallRest(name)
            else:
                # x  ->  push <segment of x> <index of x>
                self.pushVariable(name)

        # (e)  ->  <e>
        elif self.accept("("):
            self.expression()
            self.expect(")")

        # -t  ->  <t>, neg        ~t  ->  <t>, not
        elif self.accept("-"):
            self.term()
            self.writer.writeArithmetic("neg")
        elif self.accept("~"):
            self.term()
            self.writer.writeArithmetic("not")

        else:
            self.error("term: syntax error")

    # subroutineCall: subroutineName '(' expressionList ')'
    #               | (className | varName) '.' subroutineName
    #                 '(' expressionList ')'
    #
    # The caller has already consumed the first name. There are three cases:
    #
    #   foo(x)  (method on this)  obj.foo(x)  (method on obj)  Cls.foo(x)  (function)
    #   ------------------------  --------------------------  -----------------------
    #   push pointer 0            push obj                     <x>
    #   <x>                       <x>                          call Cls.foo 1
    #   call ThisClass.foo 2      call TypeOfObj.foo 2
    #
    # A method call passes the object as an extra first argument.
    # obj.foo vs Cls.foo: if the name is in the symbol table it is a
    # variable (method call); if not, it must be a class name.
    def subroutineCallRest(self, name):
        if self.accept("."):
            subName = self.expect(IDENT)
            if self.symbols.lookup(name) is not None:
                self.pushVariable(name)
                fullName = f"{self.symbols.typeOf(name)}.{subName}"
                nArgs = 1
            else:
                fullName = f"{name}.{subName}"
                nArgs = 0
        else:
            self.writer.writePush("pointer", 0)
            fullName = f"{self.className}.{name}"
            nArgs = 1

        self.expect("(")
        nArgs += self.expressionList()
        self.expect(")")
        self.writer.writeCall(fullName, nArgs)

    # expressionList: (expression (',' expression)*)?
    #
    # Pushes each argument and returns how many there were.
    def expressionList(self):
        if self.peeksym() == ")":
            return 0
        self.expression()
        count = 1
        while self.accept(","):
            self.expression()
            count += 1
        return count


# ---------------------------------------------------------------------------
# 4. Driver
# ---------------------------------------------------------------------------

def compileSource(text):
    """Compile the text of one .jack file and return the VM code."""
    return CompilationEngine(tokenizer(text)).program()


def compileFile(jackPath):
    with open(jackPath) as f:
        vmCode = compileSource(f.read())
    vmPath = os.path.splitext(jackPath)[0] + ".vm"
    with open(vmPath, "w") as f:
        f.write(vmCode)
    print("Wrote", vmPath)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python3 myCompiler.py File.jack | Directory")
        sys.exit(1)
    path = sys.argv[1]
    try:
        if os.path.isdir(path):
            for fileName in sorted(os.listdir(path)):
                if fileName.endswith(".jack"):
                    compileFile(os.path.join(path, fileName))
        else:
            compileFile(path)
    except SyntaxError as e:
        print("Error:", e)
        sys.exit(1)
