def initSymbols():
    symbols = {"{","}","(",")","[","]",
               ".",",",";","+","-","*",
               "/","&","|","<",
               ">","=","~"}
    return symbols

def initKeywords():
    keywords = {'class', 'constructor', 'function',
                'method', 'field', 'static', 'var',
                'int', 'char','boolean', 'void',
                'true', 'false', 'null', 'this',
                'let', 'do', 'if', 'else', 'while',
                'return'}
    return keywords

def tokenizer(text):
    symbols = initSymbols()
    tokens = []
    current = ""

    pos = 0
    while pos < len(text):
        char = text[pos]
        if text.startswith("//", pos):
            if len(current) > 0:
                tokens.append(current)
                current = ""
            while pos < len(text) and text[pos] != "\n":
                pos += 1
        elif text.startswith("/*", pos):
            if len(current) > 0:
                tokens.append(current)
                current = ""
            pos += 2
            while pos < len(text) and not text.startswith("*/", pos):
                pos += 1
            if pos >= len(text):
                raise SyntaxError("Unterminated comment")
            pos += 1
        elif char in symbols:
            if len(current) > 0:
                tokens.append(current)
            tokens.append(char)
            current = ""
        elif char.isspace():
            if len(current) > 0:
                tokens.append(current)
                current = ""
        elif char == '"':
            if len(current) > 0:
                tokens.append(current)
                current = ""
            current += '"'
            pos += 1
            while pos < len(text) and text[pos] != '"':
                if text[pos] == "\n":
                    raise SyntaxError("Newline in string: " + current)
                current += text[pos]
                pos += 1
            if pos >= len(text):
                raise SyntaxError("Unterminated string: " + current)
            current += text[pos]
            tokens.append(current)
            current = ""
        else:
            current += char
        pos += 1
    if len(current) > 0:
        tokens.append(current)
    return tokens

SYMBOLS = initSymbols()
KEYWORDS = initKeywords()

def tokenType(token):
    """Return the category of one token, raising SyntaxError if it is invalid."""
    if token in SYMBOLS:
        return "symbol"
    elif token in KEYWORDS:
        return "keyword"
    elif token[0].isdigit():
        if not token.isdigit():
            raise SyntaxError("Invalid token: " + token)
        if int(token) > 32767:
            raise SyntaxError("Integer too large: " + token)
        return "integerConstant"
    elif token[0] == '"':
        return "stringConstant"
    else:
        for c in token:
            if not (c.isascii() and (c.isalnum() or c == "_")):
                raise SyntaxError("Invalid identifier: " + token)
        return "identifier"

def classifyTokens(tokens):
    for token in tokens:
        kind = tokenType(token)
        if kind == "stringConstant":
            print(token[1:-1], kind)
        else:
            print(token, kind)

if __name__ == "__main__":
    tokens = tokenizer("let x = a[i] + 1;")
    print(tokens)
    classifyTokens(tokens)