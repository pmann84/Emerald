# Emerald Grammar
Below is the proposed grammar for the Emerald language. This is my ill-informed attempt at writing a grammar, I have no previous experience of writing grammars or compilers. This attempts to loosely follow ENBF.

$$
\begin{align*}
\text{[WhiteSpace]} &= \text{ ``\space'' | ``\textbackslash n'' | ``\textbackslash t" | ``\textbackslash r" | ``\textbackslash f" | ``\textbackslash v" ;} \\
\text{[Digit]} &= \text{``0" | ``1" | ``2" | ``3" | ``4" | ``5" | ``6" | ``7" | ``8" | ``9" ;} \\
[\text{Terminator}] &= \text{ ``;"; } \\
[\text{Symbol}] &= \text{`` \{ " | `` \} " | ``(" | ``)" | ``=" | ``;" | ``-" | ``+" | ``*"; } \\
\\
[\text{Prog}] &= \text{\{[Stmt] | [Function]\};} \\
\\
[\text{Function}] &= \text{``fn'', [Identifier], ``('', [ [Input], \{``,'', [Input]\} ], ``)'', [ ``->'', [TypeName] ], [Scope];} \\
[\text{Input}] &= \text{[Identifier], ``:'', [TypeName];} \\
\\
\text{[SingleLineComment]} &= \text{``\#'', [Any Character except newline];}\\
\text{[MultiLineComment]} &= \text{``\#*'', [Any Character including newline], ``*\#'';}\\
[\text{Comment}] &= \text{[SingleLineComment] | [MultiLineComment];}\\ 
\\
[\text{Expr}] &= [\text{Term}] \space | \space [\text{BinaryExpr}] \space | \space [\text{RelationalExpr}] \space | \space [\text{EqualityExpr}];\\
\\
[\text{BinaryExpr}] &= [\text{Expr}],\space *,\space [\text{Expr}] & \text{prec = 1} \\
&| \space [\text{Expr}],\space /,\space [\text{Expr}] & \text{prec = 1} \\
&| \space [\text{Expr}],\space +,\space [\text{Expr}] & \text{prec = 0} \\
&| \space [\text{Expr}],\space -,\space [\text{Expr}]; & \text{prec = 0} \\
\\
[\text{RelationalExpr}] &= [\text{Expr}],\space <,\space [\text{Expr}]\\
&| \space [\text{Expr}],\space >,\space [\text{Expr}]\\
&| \space [\text{Expr}],\space <=,\space [\text{Expr}]\\
&| \space [\text{Expr}],\space >=,\space [\text{Expr}]\\
\\
[\text{EqualityExpr}] &= [\text{Expr}],\space ==,\space [\text{Expr}]\\
&| \space [\text{Expr}],\space !=,\space [\text{Expr}]\\
\\
[\text{IntegerLiteral}] &= \text{[Digit], \{[Digit]\};} \\
[\text{FloatLiteral}] &= \text{[Digit], \{[Digit]\}, ``.'', [Digit], \{[Digit]\};} \\
[\text{BoolLiteral}] &= \text{``true'' | ``false'';} \\
\\
[\text{Term}] &= [\text{IntegerLiteral}] \\
&| \space [\text{FloatLiteral}] \\
&| \space [\text{BoolLiteral}] \\
&| \space [\text{Identifier}] \\
&| \space [\text{Call}] \\
&| \space \text{``(''}, \text{[Expr]}, \text{``)''};\\
\\
[\text{Call}] &= \text{[Identifier], ``('', [ [Expr], \{``,'', [Expr]\} ], ``)'';} \\
\\
[\text{Scope}] &= \text{ ``\{'', \{[Stmt]\}, ``\}'';} \\
\\
[\text{Stmt}] &= \text{``return'', [Expr], [Terminator]} \\ 
&| \space \text{``def'', [Identifier], [OptionalType], ``='', [Expr], [Terminator]} \\
&| \space \text{``mut'', [Identifier], [OptionalType], ``='', [Expr], [Terminator]} \\
&| \space [\text{Identifier}], \text{``=''}, [\text{Expr}], [\text{Terminator}] \\
&| \space [\text{Call}], [\text{Terminator}] \\
&| \space [\text{Scope}] \\
&| \space [\text{Comment}] \\
&| \space \text{``if''}, \text{``(''}, \text{[Expr]}, \text{``)''}, [\text{Scope}], [\text{IfPredicate}] \\
&| \space \text{``while''}, \text{``(''}, \text{[Expr]}, \text{``)''}, [\text{Scope}] \\
&| \space \text{``for''}, \text{``(''}, [\text{LoopEnd}], [\text{LoopLimiter}], [\text{Identifier}], [\text{LoopLimiter}], [\text{LoopEnd}], \text{``)''}, [\text{Scope}]; \\
\\
[\text{LoopEnd}] &= [\text{Term}] \space | \space [\text{BinaryExpr}]; & \text{a comparison needs its own brackets} \\
\\
[\text{LoopLimiter}] &= \text{``<'' | ``<=''}; \\
\\
[\text{OptionalType}] &= \text{[ ``:'', [TypeName] ];} \\
\\
[\text{TypeName}] &= \text{``int'' | ``float'' | ``bool'';} \\
\\
[\text{IfPredicate}] &= \text{``else''}, \text{``if''}, \text{``(''}, [\text{Expr}], \text{``)''}, [\text{Scope}], [\text{IfPredicate}] \\
&| \space \text{else}, [\text{Scope}] \\
&| \space \epsilon; \\
\\
\end{align*}
$$

