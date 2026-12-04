"""从 C-- 源文件检查词法、SLR 输出、LLVM 运行结果和错误诊断。"""
from pathlib import Path
import json
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / 'build' / ('cmmc.exe' if sys.platform == 'win32' else 'cmmc')


def run(*args, status=0):
    p = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    if p.returncode != status:
        sys.exit(f'{args}: expected {status}, got {p.returncode}\n{p.stdout}{p.stderr}')
    return p


def check(tmp):
    src, ir, bc = (tmp / f'test.{ext}' for ext in ('sy', 'll', 'bc'))
    dump = tmp / 'automata.json'
    lex = run(EXE, '--lex', '--symbols', '--dump-automata', dump, 'tests/custom/unary_not.sy').stdout
    for line in ('=\t<OP,11>', ';\t<SE,24>', '!\t<OP,26>', '!=\t<OP,17>', '3.14\t<FLOAT,3.14>', '1\ta\t2\t9\t3'):
        assert line in lex.splitlines(), line
    tables = json.loads(dump.read_text())
    assert 0 < tables['min_dfa']['state_count'] <= tables['dfa']['state_count']
    for name, errors in [('test1', 0), ('test2', 4), ('test3', 6)]:
        lex = run(EXE, '--lex', f'tests/lexer_lab3/{name}.sy').stdout
        assert lex.count('<ERROR,') == errors, name

    example = 'tests/parser_lab4/example.sy'
    table = tmp / 'slr.txt'
    trace = run(EXE, '--parse', '--dump-slr', table, example).stdout.splitlines()
    assert table.read_text() == (ROOT / 'docs/slr_table.txt').read_text()
    rules = run(EXE, '--rules', example).stdout.splitlines()
    grammar = set(table.read_text().split('[FIRST]')[0].splitlines())
    reductions = []
    for step, line in enumerate(trace, 1):
        number, symbols, action = line.split('\t')
        assert number == str(step) and '#' in symbols and action in ('move', 'reduction', 'accept'), line
        if action == 'reduction':
            reductions.append(symbols.split('#')[0])
    assert trace[-1].endswith('\tProgram#EOF\taccept')
    assert all(rule.split('\t', 1)[1] in grammar for rule in rules)
    assert reductions == [rule.split('\t')[2].split(' ->')[0] for rule in rules]
    assert any(rule.startswith('11\t') and '\tfuncDef ->' in rule for rule in rules)
    for name, position in [('test2', '8:12'), ('test3', '9:12')]:
        failed = run(EXE, '--parse', f'tests/parser_lab4/{name}.sy', status=1)
        assert failed.stdout.endswith('#>=\terror\n') and f"{position}: unexpected '>='" in failed.stderr
    failed = run(EXE, '--strict-lex', '--parse', 'tests/lexer_lab3/test2.sy', status=1)
    assert not failed.stdout and '[Lexical Error]' in failed.stderr

    programs = {'parser_lab4/example': 0, 'parser_lab4/test1': 0, 'lexer_lab3/test1': 0,
                'custom/all_features': 10, 'custom/unary_not': 0, 'custom/constants': 6,
                'custom/conversions': 5, 'custom/short_circuit': 2, 'custom/branches': 12}
    for name, expected in programs.items():
        run(EXE, '--ir', f'tests/{name}.sy', '-o', ir)
        run('llvm-as', ir, '-o', bc)
        assert not run('lli', bc, status=expected).stderr, name
        print(f'{name}.sy: {expected}')

    invalid = [
        ('int main(){@return 0;}', "[Lexical Error] Line 1, Col 12"),
        ('float f(){}', "[Syntax Error] 1:8: unexpected '('"),
        ('int main(){\n  return (1 < 2);}', "[Syntax Error] 2:13: unexpected '<'"),
        ('int main(){if ((1<2)) return 1;}', "unexpected '<'"),
        ('int main(){return 2.5 % 2;}', "'%' requires integer operands"),
        ('int f(int a){int a; return a;}', "redefinition of 'a'"),
        ('int f(){return 1;} int main(){int f; return f();}', "'f' is not a function"),
        ('int main(){return main(1);}', 'wrong number of arguments'),
        ('void f(){} int main(){return f()+1;}', 'cannot convert void'),
        ('void f(){return 2;}', 'void function cannot return a value'),
        ('int f(){return;}', 'int function must return a value'),
        ('int main(){return 0; x=1;}', "undeclared name 'x'"),
        ('int main(){const int x=1; x=2;}', "cannot assign to 'x'"),
        ('int g; const int c=g;', "'g' is not a constant"),
        ('const int n=3/0;', 'division by zero'),
    ]
    for source, expected in invalid:
        src.write_text(source)
        failed = run(EXE, '--ir', src, status=1)
        assert not failed.stdout and expected in failed.stderr, (source, failed.stderr)
    print(f'{len(programs)} programs assembled and executed; {len(invalid)} invalid programs rejected')


if __name__ == '__main__':
    for tool in ('llvm-as', 'lli'):
        if not shutil.which(tool):
            sys.exit(f'{tool} is required for IR tests; add LLVM to PATH')
    with TemporaryDirectory() as directory:
        check(Path(directory))
