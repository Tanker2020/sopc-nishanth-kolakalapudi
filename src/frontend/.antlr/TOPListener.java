// Generated from /Users/nish/College_Work/CS 4620/sopc/src/frontend/TOP.g4 by ANTLR 4.13.1
import org.antlr.v4.runtime.tree.ParseTreeListener;

/**
 * This interface defines a complete listener for a parse tree produced by
 * {@link TOPParser}.
 */
public interface TOPListener extends ParseTreeListener {
	/**
	 * Enter a parse tree produced by {@link TOPParser#program}.
	 * @param ctx the parse tree
	 */
	void enterProgram(TOPParser.ProgramContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#program}.
	 * @param ctx the parse tree
	 */
	void exitProgram(TOPParser.ProgramContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#function}.
	 * @param ctx the parse tree
	 */
	void enterFunction(TOPParser.FunctionContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#function}.
	 * @param ctx the parse tree
	 */
	void exitFunction(TOPParser.FunctionContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#typeDecl}.
	 * @param ctx the parse tree
	 */
	void enterTypeDecl(TOPParser.TypeDeclContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#typeDecl}.
	 * @param ctx the parse tree
	 */
	void exitTypeDecl(TOPParser.TypeDeclContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#sumVariant}.
	 * @param ctx the parse tree
	 */
	void enterSumVariant(TOPParser.SumVariantContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#sumVariant}.
	 * @param ctx the parse tree
	 */
	void exitSumVariant(TOPParser.SumVariantContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#declaration}.
	 * @param ctx the parse tree
	 */
	void enterDeclaration(TOPParser.DeclarationContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#declaration}.
	 * @param ctx the parse tree
	 */
	void exitDeclaration(TOPParser.DeclarationContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#nameDeclaration}.
	 * @param ctx the parse tree
	 */
	void enterNameDeclaration(TOPParser.NameDeclarationContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#nameDeclaration}.
	 * @param ctx the parse tree
	 */
	void exitNameDeclaration(TOPParser.NameDeclarationContext ctx);
	/**
	 * Enter a parse tree produced by the {@code sumCtorExprWithArgs}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterSumCtorExprWithArgs(TOPParser.SumCtorExprWithArgsContext ctx);
	/**
	 * Exit a parse tree produced by the {@code sumCtorExprWithArgs}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitSumCtorExprWithArgs(TOPParser.SumCtorExprWithArgsContext ctx);
	/**
	 * Enter a parse tree produced by the {@code seqLitExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterSeqLitExpr(TOPParser.SeqLitExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code seqLitExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitSeqLitExpr(TOPParser.SeqLitExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code allocExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterAllocExpr(TOPParser.AllocExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code allocExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitAllocExpr(TOPParser.AllocExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code negNumber}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterNegNumber(TOPParser.NegNumberContext ctx);
	/**
	 * Exit a parse tree produced by the {@code negNumber}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitNegNumber(TOPParser.NegNumberContext ctx);
	/**
	 * Enter a parse tree produced by the {@code inputExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterInputExpr(TOPParser.InputExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code inputExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitInputExpr(TOPParser.InputExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code additiveExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterAdditiveExpr(TOPParser.AdditiveExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code additiveExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitAdditiveExpr(TOPParser.AdditiveExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code relationalExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterRelationalExpr(TOPParser.RelationalExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code relationalExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitRelationalExpr(TOPParser.RelationalExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code sliceExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterSliceExpr(TOPParser.SliceExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code sliceExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitSliceExpr(TOPParser.SliceExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code deRefExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterDeRefExpr(TOPParser.DeRefExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code deRefExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitDeRefExpr(TOPParser.DeRefExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code numExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterNumExpr(TOPParser.NumExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code numExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitNumExpr(TOPParser.NumExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code parenExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterParenExpr(TOPParser.ParenExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code parenExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitParenExpr(TOPParser.ParenExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code lengthExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterLengthExpr(TOPParser.LengthExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code lengthExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitLengthExpr(TOPParser.LengthExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code indexExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterIndexExpr(TOPParser.IndexExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code indexExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitIndexExpr(TOPParser.IndexExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code varExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterVarExpr(TOPParser.VarExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code varExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitVarExpr(TOPParser.VarExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code lambdaExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterLambdaExpr(TOPParser.LambdaExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code lambdaExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitLambdaExpr(TOPParser.LambdaExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code refExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterRefExpr(TOPParser.RefExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code refExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitRefExpr(TOPParser.RefExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code multiplicativeExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterMultiplicativeExpr(TOPParser.MultiplicativeExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code multiplicativeExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitMultiplicativeExpr(TOPParser.MultiplicativeExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code funAppExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterFunAppExpr(TOPParser.FunAppExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code funAppExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitFunAppExpr(TOPParser.FunAppExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code equalityExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterEqualityExpr(TOPParser.EqualityExprContext ctx);
	/**
	 * Exit a parse tree produced by the {@code equalityExpr}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitEqualityExpr(TOPParser.EqualityExprContext ctx);
	/**
	 * Enter a parse tree produced by the {@code sumCtorExprNoArgs}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void enterSumCtorExprNoArgs(TOPParser.SumCtorExprNoArgsContext ctx);
	/**
	 * Exit a parse tree produced by the {@code sumCtorExprNoArgs}
	 * labeled alternative in {@link TOPParser#expr}.
	 * @param ctx the parse tree
	 */
	void exitSumCtorExprNoArgs(TOPParser.SumCtorExprNoArgsContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#statement}.
	 * @param ctx the parse tree
	 */
	void enterStatement(TOPParser.StatementContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#statement}.
	 * @param ctx the parse tree
	 */
	void exitStatement(TOPParser.StatementContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#assignStmt}.
	 * @param ctx the parse tree
	 */
	void enterAssignStmt(TOPParser.AssignStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#assignStmt}.
	 * @param ctx the parse tree
	 */
	void exitAssignStmt(TOPParser.AssignStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#blockStmt}.
	 * @param ctx the parse tree
	 */
	void enterBlockStmt(TOPParser.BlockStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#blockStmt}.
	 * @param ctx the parse tree
	 */
	void exitBlockStmt(TOPParser.BlockStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#whileStmt}.
	 * @param ctx the parse tree
	 */
	void enterWhileStmt(TOPParser.WhileStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#whileStmt}.
	 * @param ctx the parse tree
	 */
	void exitWhileStmt(TOPParser.WhileStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#ifStmt}.
	 * @param ctx the parse tree
	 */
	void enterIfStmt(TOPParser.IfStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#ifStmt}.
	 * @param ctx the parse tree
	 */
	void exitIfStmt(TOPParser.IfStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#rangeForStmt}.
	 * @param ctx the parse tree
	 */
	void enterRangeForStmt(TOPParser.RangeForStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#rangeForStmt}.
	 * @param ctx the parse tree
	 */
	void exitRangeForStmt(TOPParser.RangeForStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#seqForStmt}.
	 * @param ctx the parse tree
	 */
	void enterSeqForStmt(TOPParser.SeqForStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#seqForStmt}.
	 * @param ctx the parse tree
	 */
	void exitSeqForStmt(TOPParser.SeqForStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#outputStmt}.
	 * @param ctx the parse tree
	 */
	void enterOutputStmt(TOPParser.OutputStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#outputStmt}.
	 * @param ctx the parse tree
	 */
	void exitOutputStmt(TOPParser.OutputStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#errorStmt}.
	 * @param ctx the parse tree
	 */
	void enterErrorStmt(TOPParser.ErrorStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#errorStmt}.
	 * @param ctx the parse tree
	 */
	void exitErrorStmt(TOPParser.ErrorStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#returnStmt}.
	 * @param ctx the parse tree
	 */
	void enterReturnStmt(TOPParser.ReturnStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#returnStmt}.
	 * @param ctx the parse tree
	 */
	void exitReturnStmt(TOPParser.ReturnStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#caseStmt}.
	 * @param ctx the parse tree
	 */
	void enterCaseStmt(TOPParser.CaseStmtContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#caseStmt}.
	 * @param ctx the parse tree
	 */
	void exitCaseStmt(TOPParser.CaseStmtContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#caseArm}.
	 * @param ctx the parse tree
	 */
	void enterCaseArm(TOPParser.CaseArmContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#caseArm}.
	 * @param ctx the parse tree
	 */
	void exitCaseArm(TOPParser.CaseArmContext ctx);
	/**
	 * Enter a parse tree produced by {@link TOPParser#pattern}.
	 * @param ctx the parse tree
	 */
	void enterPattern(TOPParser.PatternContext ctx);
	/**
	 * Exit a parse tree produced by {@link TOPParser#pattern}.
	 * @param ctx the parse tree
	 */
	void exitPattern(TOPParser.PatternContext ctx);
}