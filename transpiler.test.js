'use strict';

const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const { transpile } = require('./transpiler');

test('example program transpiles completely', () => {
  const source = fs.readFileSync(require.resolve('./main.flow'), 'utf8');
  const c = transpile(source);

  assert.match(c, /flow_mul\(flow_add\(10LL, 5LL\), 2LL\)/);
  assert.match(c, /flow_print_text\("Alir aman"\)/);
  assert.match(c, /flow_print_text\("rust dan alir"\)/);
  assert.match(c, /flow_print\(60LL\)/);
});

test('inlines reusable numeric transforms and statically unrolls pipelines', () => {
  const c = transpile([
    'fungsi kali_dua = kali(2)',
    '10 -> tambah(5) -> kali_dua -> cetak',
    'ulang(2) 7 -> tambah(1) -> cetak',
  ].join('\n'));

  assert.match(c, /flow_mul\(flow_add\(10LL, 5LL\), 2LL\)/);
  assert.equal((c.match(/flow_add\(7LL, 1LL\)/g) || []).length, 2);
});

test('allows an empty program and a zero-iteration unroll', () => {
  const c = transpile('ulang(0) 7 -> cetak');
  assert.match(c, /int main\(void\) \{\s+return 0;/);
});

test('minimal generated C compiles cleanly with strict warnings', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-test-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));

  const cases = [
    { source: '7 -> cetak', expected: '7\n' },
    { source: '"teks" -> cetak', expected: 'teks\n' },
    { source: '"flow_add( flow_read_byte(" -> cetak', expected: 'flow_add( flow_read_byte(\n' },
    { source: '', expected: '' },
  ];

  for (const [index, item] of cases.entries()) {
    const executable = path.join(directory, `case-${index}`);
    const compiled = spawnSync(
      'gcc',
      ['-std=c11', '-O3', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-o', executable, '-'],
      { input: transpile(item.source), encoding: 'utf8' },
    );
    assert.equal(compiled.status, 0, compiled.stderr);

    const run = spawnSync(executable, [], { encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr);
    assert.equal(run.stdout, item.expected);
  }
});

test('C bootstrap compiler translates the demo feature set without Node transpilation', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-bootstrap-test-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const root = path.dirname(require.resolve('./transpiler'));
  const bootstrap = path.join(directory, 'alir-bootstrap');
  const generatedC = path.join(directory, 'program.c');
  const executable = path.join(directory, 'program');

  const compilerBuild = spawnSync(
    'gcc',
    ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', path.join(root, 'bootstrap.c'), '-o', bootstrap],
    { encoding: 'utf8' },
  );
  assert.equal(compilerBuild.status, 0, compilerBuild.stderr);

  const transpileRun = spawnSync(
    bootstrap,
    [path.join(root, 'bootstrap.flow'), generatedC],
    { encoding: 'utf8' },
  );
  assert.equal(transpileRun.status, 0, transpileRun.stderr);

  const programBuild = spawnSync(
    'gcc',
    ['-std=c11', '-O3', '-Wall', '-Wextra', '-Werror', generatedC, '-o', executable],
    { encoding: 'utf8' },
  );
  assert.equal(programBuild.status, 0, programBuild.stderr);

  const run = spawnSync(executable, [], { input: 'AAB', encoding: 'utf8' });
  assert.equal(run.status, 0, run.stderr);
  assert.equal(
    run.stdout,
    '30\n-15\n5\n66\n1\n20\n8\n8\nAlir -> berjalan\n16\n65\nAlir aman\n' +
      'rust dan alir\naman\n1\n1\nkata: "aman"\n3\n20\n60\n',
  );

  const foldSource = path.join(directory, 'fold.flow');
  const foldC = path.join(directory, 'fold.c');
  const foldExecutable = path.join(directory, 'fold');
  fs.writeFileSync(
    foldSource,
    'baca_lipat(0,7) -> jumlahkan -> cetak\nbaca_lipat(3,5) -> jumlahkan -> cetak\n',
  );
  const foldTranspile = spawnSync(bootstrap, [foldSource, foldC], { encoding: 'utf8' });
  assert.equal(foldTranspile.status, 0, foldTranspile.stderr);
  const foldBuild = spawnSync(
    'gcc',
    ['-std=c11', '-O3', '-Wall', '-Wextra', '-Werror', foldC, '-o', foldExecutable],
    { encoding: 'utf8' },
  );
  assert.equal(foldBuild.status, 0, foldBuild.stderr);
  const foldRun = spawnSync(foldExecutable, [], { input: 'ABC', encoding: 'utf8' });
  assert.equal(foldRun.status, 0, foldRun.stderr);
  assert.equal(foldRun.stdout, '7\n203\n');
  const foldEarlyEof = spawnSync(foldExecutable, [], { input: 'AB', encoding: 'utf8' });
  assert.notEqual(foldEarlyEof.status, 0);
  assert.match(foldEarlyEof.stderr, /input ended before baca_lipat completed/);
});

test('C bootstrap compiler rejects invalid input before creating generated C', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-bootstrap-error-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const root = path.dirname(require.resolve('./transpiler'));
  const bootstrap = path.join(directory, 'alir-bootstrap');
  const compilerBuild = spawnSync(
    'gcc',
    ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', path.join(root, 'bootstrap.c'), '-o', bootstrap],
    { encoding: 'utf8' },
  );
  assert.equal(compilerBuild.status, 0, compilerBuild.stderr);
  const cases = [
    {
      name: 'overflow',
      source: '9223372036854775807 -> tambah(1) -> cetak\n',
      expectedError: /overflows signed 64-bit integer/,
    },
    {
      name: 'unknown-function',
      source: '10 -> belum_ada -> cetak\n',
      expectedError: /unknown function/,
    },
    {
      name: 'unroll-limit',
      source: 'ulang(10001) 1 -> cetak\n',
      expectedError: /between 0 and 10000/,
    },
    {
      name: 'list-index',
      source: '[1,2] -> byte(2) -> cetak\n',
      expectedError: /outside the static list/,
    },
    {
      name: 'text-index',
      source: '"Alir" -> byte(4) -> cetak\n',
      expectedError: /outside literal bounds/,
    },
    {
      name: 'text-escape',
      source: '"a\\/b" -> cetak\n',
      expectedError: /invalid or oversized ASCII text literal/,
    },
    {
      name: 'list-overflow',
      source: '[9223372036854775807,1] -> jumlah -> cetak\n',
      expectedError: /sum overflows signed 64-bit integer/,
    },
    {
      name: 'fold-limit',
      source: 'baca_lipat(4097,0) -> jumlahkan -> cetak\n',
      expectedError: /count must be between 0 and 4096/,
    },
    {
      name: 'fold-overflow',
      source: 'baca_lipat(1,9223372036854775807) -> jumlahkan -> cetak\n',
      expectedError: /sum may overflow signed 64-bit integer/,
    },
  ];

  for (const item of cases) {
    const input = path.join(directory, `${item.name}.flow`);
    const output = path.join(directory, `${item.name}.c`);
    fs.writeFileSync(input, item.source);

    const result = spawnSync(bootstrap, [input, output], { encoding: 'utf8' });
    assert.notEqual(result.status, 0);
    assert.match(result.stderr, item.expectedError);
    assert.equal(fs.existsSync(output), false);
  }
});

test('rejects integer overflow and division by zero before emitting C', () => {
  assert.throws(
    () => transpile('9223372036854775807 -> tambah(1) -> cetak'),
    /overflows signed 64-bit integer/,
  );
  assert.throws(
    () => transpile('5 -> bagi(0) -> cetak'),
    /division by zero/,
  );
});

test('rejects out-of-range static collection and text indexes', () => {
  assert.throws(
    () => transpile('[10,20] -> byte(2) -> cetak'),
    /outside the compile-time list/,
  );
  assert.throws(
    () => transpile('"Alir" -> byte(4) -> cetak'),
    /outside the text literal/,
  );
});

test('checks streamed-byte arithmetic over the full byte range', () => {
  const c = transpile('baca_byte -> tambah(1) -> cetak');
  assert.match(c, /flow_add\(flow_read_byte\(\), 1LL\)/);
  assert.throws(
    () => transpile('baca_byte -> tambah(9223372036854775807) -> cetak'),
    /overflows signed 64-bit integer/,
  );
});

test('folds a compile-time-bounded byte stream through a static buffer', (context) => {
  const source = [
    'baca_lipat(0,7) -> jumlahkan -> cetak',
    'baca_lipat(3,5) -> jumlahkan -> cetak',
  ].join('\n');
  const c = transpile(source);
  assert.match(c, /static unsigned char flow_input_buffer\[4096\]/);
  assert.doesNotMatch(c, /\b(?:malloc|free)\s*\(/);

  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-fold-test-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const executable = path.join(directory, 'fold');
  const compiled = spawnSync(
    'gcc',
    ['-std=c11', '-O3', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-o', executable, '-'],
    { input: c, encoding: 'utf8' },
  );
  assert.equal(compiled.status, 0, compiled.stderr);

  const run = spawnSync(executable, [], { input: 'ABC', encoding: 'utf8' });
  assert.equal(run.status, 0, run.stderr);
  assert.equal(run.stdout, '7\n203\n');

  const earlyEof = spawnSync(executable, [], { input: 'AB', encoding: 'utf8' });
  assert.notEqual(earlyEof.status, 0);
  assert.match(earlyEof.stderr, /input ended before baca_lipat completed/);

  assert.throws(
    () => transpile('baca_lipat(4097,0) -> jumlahkan -> cetak'),
    /count must be between 0 and 4096/,
  );
  assert.throws(
    () => transpile('baca_lipat(1,9223372036854775807) -> jumlahkan -> cetak'),
    /sum may overflow signed 64-bit integer/,
  );
});

test('evaluates static text operations and collection sums at compile time', () => {
  const c = transpile([
    '"Alir -> aman" -> huruf_kecil -> potong(8,4) -> cetak',
    '"Alir -> aman" -> mengandung("->") -> cetak',
    '[10,20,30] -> jumlah -> cetak',
  ].join('\n'));

  assert.match(c, /flow_print_text\("aman"\)/);
  assert.match(c, /flow_print\(1LL\)/);
  assert.match(c, /flow_print\(60LL\)/);
});

test('rejects a statically overflowing collection sum', () => {
  assert.throws(
    () => transpile('[9223372036854775807,1] -> jumlah -> cetak'),
    /sum overflows signed 64-bit integer/,
  );
});

test('rejects text escapes the C bootstrap does not support', () => {
  for (const source of [
    String.raw`"a\/b" -> cetak`,
    String.raw`"\u0041" -> cetak`,
    String.raw`"\b" -> cetak`,
  ]) {
    assert.throws(() => transpile(source), /unsupported text escape/);
  }
});

test('C bootstrap ignores a UTF-8 byte-order mark', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-bom-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const root = path.dirname(require.resolve('./transpiler'));
  const bootstrap = path.join(directory, 'alir-bootstrap');
  const build = spawnSync(
    'gcc',
    ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', path.join(root, 'bootstrap.c'), '-o', bootstrap],
    { encoding: 'utf8' },
  );
  assert.equal(build.status, 0, build.stderr);

  const input = path.join(directory, 'bom.flow');
  const output = path.join(directory, 'bom.c');
  const executable = path.join(directory, 'bom');
  fs.writeFileSync(input, '\uFEFF1 -> cetak\n');

  const transpiled = spawnSync(bootstrap, [input, output], { encoding: 'utf8' });
  assert.equal(transpiled.status, 0, transpiled.stderr);

  const compiled = spawnSync(
    'gcc',
    ['-std=c11', '-O3', '-Wall', '-Wextra', '-Werror', output, '-o', executable],
    { encoding: 'utf8' },
  );
  assert.equal(compiled.status, 0, compiled.stderr);

  const run = spawnSync(executable, [], { encoding: 'utf8' });
  assert.equal(run.stdout, '1\n');
});

test('C bootstrap and JS transpiler agree on the shared subset', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-parity-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const root = path.dirname(require.resolve('./transpiler'));
  const bootstrap = path.join(directory, 'alir-bootstrap');
  const build = spawnSync(
    'gcc',
    ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', path.join(root, 'bootstrap.c'), '-o', bootstrap],
    { encoding: 'utf8' },
  );
  assert.equal(build.status, 0, build.stderr);

  const corpus = [
    { source: '1 -> tambah(2) -> kali(3) -> cetak\n', input: '', expected: '9\n' },
    { source: '5 -> sama_dengan(5) -> pilih(10,20) -> cetak\n', input: '', expected: '10\n' },
    { source: '"Alir" -> gabung(" aman") -> huruf_besar -> cetak\n', input: '', expected: 'ALIR AMAN\n' },
    { source: '[10,20,30] -> jumlah -> cetak\n', input: '', expected: '60\n' },
    { source: 'baca_byte -> tambah(1) -> cetak\n', input: 'A', expected: '66\n' },
    { source: 'baca_lipat(3, 5) -> jumlahkan -> cetak\n', input: 'ABC', expected: '203\n' },
  ];

  for (const [index, item] of corpus.entries()) {
    const flow = path.join(directory, `p${index}.flow`);
    fs.writeFileSync(flow, item.source);

    const fromBootstrap = path.join(directory, `p${index}-bootstrap.c`);
    const fromJs = path.join(directory, `p${index}-js.c`);
    const bootstrapRun = spawnSync(bootstrap, [flow, fromBootstrap], { encoding: 'utf8' });
    assert.equal(bootstrapRun.status, 0, bootstrapRun.stderr);
    fs.writeFileSync(fromJs, transpile(item.source));

    const outputs = [];
    for (const [label, cFile] of [['bootstrap', fromBootstrap], ['js', fromJs]]) {
      const executable = path.join(directory, `p${index}-${label}`);
      const compiled = spawnSync(
        'gcc',
        ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', cFile, '-o', executable],
        { encoding: 'utf8' },
      );
      assert.equal(compiled.status, 0, `${label}: ${compiled.stderr}`);
      outputs.push(spawnSync(executable, [], { encoding: 'utf8', input: item.input }));
    }

    assert.equal(outputs[0].stdout, item.expected, `bootstrap output for ${item.source}`);
    assert.equal(outputs[1].stdout, item.expected, `js output for ${item.source}`);
  }
});

test('rejects a NUL byte in the source', () => {
  assert.throws(() => transpile('1 -> cetak\n\u0000'), /NUL byte/);
});

test('rejects a source line over the fixed byte limit', () => {
  assert.throws(() => transpile(`${'x'.repeat(4096)}\n`), /source line exceeds/);
});

test('rejects more than 256 pipeline stages', () => {
  const source = `1${' -> tambah(1)'.repeat(256)} -> cetak\n`;
  assert.throws(() => transpile(source), /too many pipeline stages/);
});

test('rejects an expanded program over 10000 statements', () => {
  assert.throws(() => transpile('1 -> cetak\n'.repeat(10001)), /exceeds 10000 statements/);
});

test('refuses to overwrite the input file', (context) => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'alir-overwrite-'));
  context.after(() => fs.rmSync(directory, { recursive: true, force: true }));
  const flow = path.join(directory, 'same.flow');
  fs.writeFileSync(flow, '1 -> cetak\n');

  const result = spawnSync(
    process.execPath,
    [require.resolve('./transpiler'), flow, '-o', flow],
    { encoding: 'utf8' },
  );
  assert.notEqual(result.status, 0);
  assert.match(result.stderr, /refusing to overwrite the input file/);
  assert.equal(fs.readFileSync(flow, 'utf8'), '1 -> cetak\n');
});
