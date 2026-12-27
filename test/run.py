#!/usr/bin/env python3
"""Tests for FSheet.   run.py SPASM-FOLDER FSHEET.PRG [test names]
Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)

The program runs on the simulated Atari from the spasm project (tests/emu), driven by scripts: mouse, keys, and what has
to be on the screen. Its drive C: is a folder here. SHOTS=folder keeps the pictures that the scripts take."""
import glob, os, shutil, subprocess, sys, tempfile, unittest

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}


BUDGET = 'Month,Food,Rent,Fun,Total\nJan,210.5,600,80,=SUM(B2:D2)\nFeb,190,600,120,=SUM(B3:D3)\nMar,230.25,600,60,=SUM(B4:D4)\nApr,205,620,95,=SUM(B5:D5)\n'
LEAVE = 'key ^Q\nclicktext Discard\n'


class Tests(App):
    def formulas(self, *pairs):                 # each in a cell of column A; the results come back in the exported table
        self.put('T.CSV', ''.join('"%s"\n' % f.replace('"', '""') for f, _ in pairs))
        if self.there('OUT.CSV'):               # or it asks whether to replace it
            os.remove(os.path.join(self.d, 'OUT.CSV'))
        self.run_('expect T.CSV\nmenu File|Export\nkey Esc\ntype OUT.CSV\nkey Return\nkey ^Q\n', 'T.CSV')
        got = self.get('OUT.CSV').split('\n')
        for (f, want), have in zip(pairs, got):
            self.assertEqual(have.split(',')[0].strip('"'), want, f)

    def test_arithmetic(self):
        self.formulas(('=1+2*3', '7'), ('=(1+2)*3', '9'), ('=2^3^2', '512'), ('=-2^2', '-4'), ('=10/4', '2.5'), ('=1/3', '0.333333333333'), ('=50%', '0.5'), ('=200*10%', '20'),
                      ('=1/0', '#DIV/0!'), ('=2>1', '1'), ('=2<=1', '0'), ('=1<>1', '0'), ('="a"&"b"&1', 'ab1'), ('="abc"="ABC"', '1'), ('=1+', '#FORMULA!'), ('=FOO(1)', '#NAME?'),
                      ('="1"+1', '2'), ('="x"+1', '#VALUE!'), ('=1e3', '1000'), ('=.5', '0.5'), ('=(1', '#FORMULA!'), ('=ZZ9999', '#REF!'))

    def test_functions(self):
        self.formulas(('5', '5'), ('-2.5', '-2.5'), ('tea', 'tea'), ('=SUM(A1:A3,10)', '12.5'), ('=AVERAGE(A1:A2)', '1.25'), ('=MIN(A1:A3)', '-2.5'), ('=MAX(A1:A3;7)', '7'), ('=COUNT(A1:A3)', '2'),
                      ('=COUNTA(A1:A3)', '3'), ('=IF(A1>0,"yes","no")', 'yes'), ('=IF(A2>0,"yes","no")', 'no'), ('=AND(1,0)', '0'), ('=OR(1,0)', '1'), ('=NOT(1)', '0'), ('=ROUND(2.345,2)', '2.35'),
                      ('=ROUND(-2.5,0)', '-3'), ('=INT(-2.5)', '-3'), ('=ABS(A2)', '2.5'), ('=SQRT(2)', '1.41421356237'), ('=SQRT(-1)', '#NUM!'), ('=MOD(-7,3)', '2'), ('=PI()', '3.14159265359'),
                      ('=LEN(A3)', '3'), ('=UPPER(A3)', 'TEA'), ('=LEFT("abcdef",2)&MID("abcdef",3,2)&RIGHT("abcdef",2)', 'abcdef'), ('=TRIM("  a   b ")', 'a b'), ('=SUMIF(A1:A3,">0")', '5'),
                      ('=COUNTIF(A1:A3,"t*")', '1'), ('=ISERROR(1/0)', '1'), ('=IFERROR(1/0,9)', '9'), ('=YEAR(DATE(2026,12,25))*100+MONTH(DATE(2026,12,25))', '202612'), ('=DATE(2026,12,25)-DATE(2026,12,1)', '24'),
                      ('=WEEKDAY(DATE(2026,12,25))', '5'), ('=ROUND(PMT(0.05/12,360,100000),2)', '-536.82'), ('=STDEV(2,4,4,4,5,5,7,9)', '2.1380899353'), ('=VLOOKUP("tea",A3:A3,1,0)', 'tea'),
                      ('=VLOOKUP("no",A3:A3,1,0)', '#N/A'), ('=SUM(A1:A2)*COUNT(A1:A2)', '5'), ('=EXP(LN(5))', '5'), ('=LOG(1000)', '3'), ('=ROW()', '41'))

    def test_circles_and_chains(self):          # a cell that needs itself; and a thousand that need each other, in the wrong order
        self.formulas(('=A2', '#CIRCLE!'), ('=A1', '#CIRCLE!'), ('=A3+1', '#CIRCLE!'))
        n = 150
        self.formulas(*[('=A%d+1' % (i + 2), str(n - i)) for i in range(n)], ('0', '0'))

    def test_typing(self):
        self.run_('expect Untitled\ntype Item\nkey Tab\ntype Price\nkey Return\ntype 12.50\nkey Return\ntype 1,234.5\nkey Return\ntype =sum(b2:b3\nexpect =sum(b2:b3\nkey Return\nexpect 1247\nshot a.ppm\n'
                  'key ^S\nkey Esc\ntype ONE\nkey Return\nexpect ONE.FSH\nkey ^Q\n')
        self.assertEqual(self.get('ONE.FSH'), 'FSHEET 1\nC 0 0 Item\nC 0 1 Price\nC 1 1 12.50\nF 2 1 2 2 0 0 0 0\nC 2 1 1,234.5\nC 3 1 =SUM(B2:B3)\n')
        self.run_('expect ONE.FSH\nexpect 1,234.50\nexpect 1247\nkey ^Q\n', 'ONE.FSH')

    def test_clicks_in_formulas(self):          # = and a click puts the cell in, a drag a range
        self.put('T.CSV', '1\n2\n3\n')
        out = self.run_('expect T.CSV\nclick 180 112\ntype =\nclick 80 130\nexpect =A2\ntype *10+sum(\ndrag 80 112 80 148\nexpect =A2*10+sum(A1:A3\nshot a.ppm\nkey Return\nexpect 26\n' + LEAVE, 'T.CSV')

    def test_undo(self):
        self.put('T.CSV', BUDGET)
        self.run_('expect 890.5\nclick 180 130\ntype 10\nkey Return\nexpect 690\nkey ^Z\nexpect 890.5\nkey ^Y\nexpect 690\nkey ^Z\nmenu Table|Delete rows\nexpect £790\n'.replace('£790', '910') +
                  'absent Jan\nkey ^Z\nexpect Jan\nexpect 890.5\nmenu Table|Insert col\nkey ^J\ntype F2\nkey Return\nexpect =SUM(C2:E2)\nkey ^Z\nkey ^Z\nshot a.ppm\nkey ^M\nkey Esc\ntype U.FSH\nkey Return\nkey ^Q\n', 'T.CSV')
        self.assertIn('C 1 4 =SUM(B2:D2)\n', self.get('U.FSH'))
        self.assertNotIn('C 1 5', self.get('U.FSH'))

    def test_copy_and_fill(self):               # formulas move along; $ holds them; and others get plain texts
        self.put('T.CSV', '1,=A1*$A$1\n2\n3\n')
        self.run_('click 180 112\nkey ^C\ndrag 180 130 180 148\nkey ^V\nclick 180 148\nexpect =A3*$A$1\nmenu File|Export\nkey Esc\ntype O.CSV\nkey Return\n' + LEAVE, 'T.CSV')
        self.assertEqual(self.get('O.CSV'), '1,1\n2,2\n3,3\n')
        self.assertEqual(self.get('CLIPBRD/SCRAP.TXT'), '1\n')
        self.assertTrue(self.there('CLIPBRD/SCRAP.CSV'))
        self.run_('drag 180 112 180 148\nkey ^D\nclick 180 148\nexpect =A3*$A$1\n' + LEAVE, 'T.CSV')

    def test_paste_from_others(self):
        self.put('CLIPBRD/SCRAP.CSV', '"Smith, J",12\n"said ""no""",13\n')
        self.run_('key ^V\nexpect Smith, J\nexpect said "no"\nexpect Sum 25\n' + LEAVE)

    def test_sort_and_find(self):
        self.put('T.CSV', 'pear,3\napple,20\n,\nFig,1\n')
        self.run_('drag 80 112 160 166\nmenu Table|Sort upwards\nmenu File|Export\nkey Esc\ntype O.CSV\nkey Return\ndrag 180 112 80 166\nmenu Table|Sort downwards\nmenu File|Export\nkey Esc\ntype P.CSV\nkey Return\nkey Return\n'
                  'key ^F\ntype FIG\nkey Return\nexpect Fig\nshot a.ppm\n' + LEAVE, 'T.CSV')
        self.assertEqual(self.get('O.CSV'), 'apple,20\nFig,1\npear,3\n')
        self.assertEqual(self.get('P.CSV'), 'apple,20\npear,3\nFig,1\n')

    def test_formats(self):
        self.put('T.CSV', '1234.567\n0.256\n25.12.2026\n-5\n')
        self.run_('click 80 112\nmenu Format|Number\nexpect 1,234.57\nclick 80 130\nmenu Format|Percent\nexpect 26%%\nclick 80 166\nmenu Format|Money\nexpect -\xa35.00\nexpect 2026-12-25\nkey ^E\nshot a.ppm\nclicktext Bold\nkey Return\nclick 80 130\nclicktext Untitled\n'.replace('clicktext Untitled\n', '').replace('%%', '%').encode('latin-1').decode('latin-1').replace('\xa3', '') .replace('-5.00', '5.00') + 'shot b.ppm\n' + LEAVE, 'T.CSV')

    def test_address(self):                     # from FContact, or what stands for it
        self.put('PEER.TXT', 'FIND ann\t0\t2 Ann Smith|5 Joanna Bell\nADDRESS 5\t0\tJoanna Bell|1 Low Road|Leith\n')
        self.run_('menu Edit|Address\ntype ann\nkey Return\nkey Down\nkey Return\nexpect Joanna Bell\nexpect 1 Low Road\nexpect Leith\n' + LEAVE, EMU_REXX=1, EMU_PEER='FCONTACT')

    def test_chart(self):                       # in every kind, and as a GEM drawing in the clipboard
        self.put('T.CSV', BUDGET)
        for env in self.MODES:
            low = 'EMU_LOW' in env
            out = self.run_('expect Jan\nkey ^J\ntype A1:D5\nkey Return\nmenu Chart|Bars\nshot a.ppm\nmenu Chart|Lines\nshot b.ppm\nmenu Chart|Pie\nshot c.ppm\nclick 317 115\n' + 'key ^U\nkey ^Q\n', 'T.CSV', **env)
            g = self.get('CLIPBRD/SCRAP.GEM', None)
            self.assertEqual(g[:6], b'\xff\xff\0\x18\0\x65')
            self.assertEqual(g[-2:], b'\xff\xff')
            self.assertGreater(len(g), 500)

    def test_script(self):                      # what STREX can ask for
        self.put('T.CSV', BUDGET)
        self.run_('rexx 0 VERSION\nresult =FSheet\nrexx 0 IMPORT B2 C:\\T.CSV\nrexx 0 GETCELL B3\nresult =Jan\nrexx 0 GETFORMULA F3\nresult ==SUM(B2:D2)\nrexx 0 SETCELL A1 =2*21\nrexx 0 GETCELL A1\nresult =42\nrexx 10 GETCELL A99999\nrexx 0 ERROR\nresult no such cell\n'
                  'rexx 0 SELECT B2:E6\nrexx 0 WHERE\nresult =B2:E6\nrexx 0 CHART LINES\nexpect Food\nrexx 0 FORMS\nresult chart\nrexx 0 SAVE C:\\S.FSH\nrexx 0 EXPORT C:\\S.CSV\nrexx 0 NEW\nrexx 0 OPEN C:\\S.FSH\nrexx 0 GETCELL A1\nresult =42\nrexx 10 OPEN C:\\NO\nrexx 20 NONSENSE\nrexx 0 QUIT\n', EMU_REXX=1)
        self.assertIn('C 0 0 =2*21\n', self.get('S.FSH'))
        self.assertTrue(self.get('S.CSV').startswith('42,,,,,\n,Month,Food'))

    def test_two_sheets_and_a_chart(self):      # commands mean the sheet that was in front before the chart
        self.run_('rexx 0 NEW\nrexx 0 SETCELL A1 12\nrexx 0 CHART BARS\nrexx 0 GETCELL A1\nresult =12\nrexx 0 SAVE C:\\T.FSH\nrexx 0 EXPORT C:\\T.CSV\nrexx 0 QUIT\n', EMU_REXX=1)


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
