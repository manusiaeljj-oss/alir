#!/usr/bin/env node
'use strict';

const fs = require('node:fs');
const path = require('node:path');

const INT64_MAX = (1n << 63n) - 1n;
const INT64_MIN = -(1n << 63n);
const INPUT_CAP = 4096n;
const LINE_CAP = 4095;
const STAGE_CAP = 256;
const EXPR_CAP = 32768;
const TEXT_CAP = 4096;
const LIST_CAP = 256;
const FUNCTION_CAP = 64;
const TRANSFORM_CAP = 256;
const STATEMENT_CAP = 10000;

function fail(message) {
  console.error(`transpiler: ${message}`);
  process.exitCode = 1;
}

function parseInteger(text, lineNumber) {
  if (!/^-?\d+$/.test(text)) {
    throw new Error(`line ${lineNumber}: expected an integer literal, got "${text}"`);
  }
  const value = BigInt(text);
  if (value < INT64_MIN || value > INT64_MAX) {
    throw new Error(`line ${lineNumber}: integer is outside the supported signed 64-bit range`);
  }
  return value;
}

function parseText(text, lineNumber) {
  for (let index = 1; index < text.length - 1; index += 1) {
    if (text[index] !== '\\') continue;
    const escape = text[index + 1];
    if (!'\\"nrt'.includes(escape)) {
      throw new Error(`line ${lineNumber}: unsupported text escape "\\${escape ?? ''}"`);
    }
    index += 1;
  }
  let value;
  try {
    value = JSON.parse(text);
  } catch {
    throw new Error(`line ${lineNumber}: invalid text literal`);
  }
  if (typeof value !== 'string' || !/^[\x20-\x7e\n\r\t]*$/.test(value)) {
    throw new Error(`line ${lineNumber}: text supports printable ASCII, newline, tab, and carriage return only`);
  }
  if (value.length >= TEXT_CAP) {
    throw new Error(`line ${lineNumber}: text literal exceeds fixed limit`);
  }
  return value;
}

function parseIntegerList(text, lineNumber) {
  if (!text.startsWith('[') || !text.endsWith(']')) {
    return null;
  }
  const inside = text.slice(1, -1).trim();
  if (inside === '') return [];
  const values = inside.split(',').map((item) => parseInteger(item.trim(), lineNumber));
  if (values.length > LIST_CAP) {
    throw new Error(`line ${lineNumber}: integer list exceeds fixed ${LIST_CAP}-item limit`);
  }
  return values;
}

function cInteger(value) {
  if (value === INT64_MIN) return '(-9223372036854775807LL - 1LL)';
  return value < 0n ? `(-${-value}LL)` : `${value}LL`;
}

function splitStages(source, lineNumber) {
  const stages = [];
  let start = 0;
  let inString = false;
  let escaped = false;

  for (let i = 0; i < source.length; i += 1) {
    const character = source[i];
    if (inString) {
      if (escaped) escaped = false;
      else if (character === '\\') escaped = true;
      else if (character === '"') inString = false;
      continue;
    }
    if (character === '"') {
      inString = true;
      continue;
    }
    if (source.slice(i, i + 2) === '->') {
      if (stages.length === STAGE_CAP) {
        throw new Error(`line ${lineNumber}: too many pipeline stages`);
      }
      stages.push(source.slice(start, i).trim());
      start = i + 2;
      i += 1;
    }
  }

  if (inString || escaped) throw new Error(`line ${lineNumber}: unterminated text literal`);
  if (stages.length === STAGE_CAP) {
    throw new Error(`line ${lineNumber}: too many pipeline stages`);
  }
  stages.push(source.slice(start).trim());
  return stages;
}

function parseTransforms(source, lineNumber, functions) {
  const stages = splitStages(source, lineNumber);
  if (stages.some((stage) => stage === '')) {
    throw new Error(`line ${lineNumber}: empty pipeline stage`);
  }

  const transforms = [];
  for (const stage of stages) {
    const choose = stage.match(/^pilih\((-?\d+),(-?\d+)\)$/);
    if (choose) {
      transforms.push({
        name: 'pilih',
        truthy: parseInteger(choose[1], lineNumber),
        falsy: parseInteger(choose[2], lineNumber),
      });
      continue;
    }
    const operation = stage.match(/^(tambah|kurang|kali|bagi|lebih_dari|kurang_dari|sama_dengan|beda_dengan)\((-?\d+)\)$/);
    if (operation) {
      transforms.push({
        name: operation[1],
        argument: parseInteger(operation[2], lineNumber),
      });
      continue;
    }

    if (!/^[a-z][a-z0-9_]*$/.test(stage)) {
      throw new Error(`line ${lineNumber}: invalid stage "${stage}"`);
    }
    const reusable = functions.get(stage);
    if (!reusable) {
      throw new Error(`line ${lineNumber}: unknown function "${stage}" (define it first)`);
    }
    transforms.push(...reusable);
  }

  if (transforms.length > TRANSFORM_CAP) {
    throw new Error(`line ${lineNumber}: expanded transform list exceeds fixed limit`);
  }

  return transforms;
}

function emitTransforms(transforms, minimum, maximum, expression, lineNumber) {
  for (const transform of transforms) {
    if (expression.length >= EXPR_CAP) {
      throw new Error(`line ${lineNumber}: generated expression exceeds fixed compiler limit`);
    }
    const { name, argument } = transform;
    let nextMinimum;
    let nextMaximum;
    if (name === 'pilih') {
      const truthy = transform.truthy;
      const falsy = transform.falsy;
      nextMinimum = truthy < falsy ? truthy : falsy;
      nextMaximum = truthy > falsy ? truthy : falsy;
      expression = `((${expression}) ? ${cInteger(truthy)} : ${cInteger(falsy)})`;
      minimum = nextMinimum;
      maximum = nextMaximum;
      continue;
    } else if (name === 'lebih_dari' || name === 'kurang_dari' || name === 'sama_dengan' || name === 'beda_dengan') {
      const operator = name === 'lebih_dari' ? '>' : name === 'kurang_dari' ? '<' : name === 'sama_dengan' ? '==' : '!=';
      nextMinimum = 0n;
      nextMaximum = 1n;
      expression = `((${expression}) ${operator} ${cInteger(argument)})`;
      minimum = nextMinimum;
      maximum = nextMaximum;
      continue;
    } else if (name === 'tambah') {
      nextMinimum = minimum + argument;
      nextMaximum = maximum + argument;
    } else if (name === 'kurang') {
      nextMinimum = minimum - argument;
      nextMaximum = maximum - argument;
    } else if (name === 'kali') {
      const first = minimum * argument;
      const second = maximum * argument;
      nextMinimum = first < second ? first : second;
      nextMaximum = first > second ? first : second;
    } else {
      if (argument === 0n) {
        throw new Error(`line ${lineNumber}: division by zero is not allowed`);
      }
      if (minimum === INT64_MIN && argument === -1n) {
        throw new Error(`line ${lineNumber}: bagi result overflows signed 64-bit integer`);
      }
      const first = minimum / argument;
      const second = maximum / argument;
      nextMinimum = first < second ? first : second;
      nextMaximum = first > second ? first : second;
    }

    if (nextMinimum < INT64_MIN || nextMaximum > INT64_MAX) {
      throw new Error(`line ${lineNumber}: ${name} result overflows signed 64-bit integer`);
    }

    if (name === 'tambah' || name === 'kurang' || name === 'kali' || name === 'bagi') {
      const cName = name === 'tambah' ? 'flow_add' : name === 'kurang' ? 'flow_sub' : name === 'kali' ? 'flow_mul' : 'flow_div';
      expression = `${cName}(${expression}, ${cInteger(argument)})`;
    }
    minimum = nextMinimum;
    maximum = nextMaximum;
  }

  if (expression.length >= EXPR_CAP) {
    throw new Error(`line ${lineNumber}: generated expression exceeds fixed compiler limit`);
  }

  return expression;
}

function compilePipeline(source, lineNumber, functions) {
  const parts = splitStages(source, lineNumber);
  if (parts.length < 2 || parts.some((part) => part === '')) {
    throw new Error(`line ${lineNumber}: expected "integer -> stages -> cetak"`);
  }
  const fold = parts[0].match(/^baca_lipat\s*\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)$/);
  if (fold) {
    if (parts.length !== 3 || parts[1] !== 'jumlahkan' || parts[2] !== 'cetak') {
      throw new Error(`line ${lineNumber}: baca_lipat supports jumlahkan -> cetak`);
    }
    const count = parseInteger(fold[1], lineNumber);
    const initial = parseInteger(fold[2], lineNumber);
    if (count < 0n || count > INPUT_CAP) {
      throw new Error(`line ${lineNumber}: baca_lipat count must be between 0 and ${INPUT_CAP}`);
    }
    if (initial + count * 255n > INT64_MAX) {
      throw new Error(`line ${lineNumber}: baca_lipat sum may overflow signed 64-bit integer`);
    }
    return `    flow_print(flow_fold_sum(${count}U, ${cInteger(initial)}));`;
  }
  if (parts[0] === 'baca_byte') {
    if (parts[parts.length - 1] !== 'cetak') {
      throw new Error(`line ${lineNumber}: pipeline must end with cetak`);
    }
    const transforms = parts.slice(1, -1).flatMap((stage) => parseTransforms(stage, lineNumber, functions));
    const expression = emitTransforms(transforms, 0n, 255n, 'flow_read_byte()', lineNumber);
    return `    flow_print(${expression});`;
  }
  if (parts[0].startsWith('"')) {
    let text = parseText(parts[0], lineNumber);
    if (parts[parts.length - 1] !== 'cetak') {
      throw new Error(`line ${lineNumber}: text pipeline must end with cetak`);
    }
    const stages = parts.slice(1, -1);
    let output = 'text';
    let outputNeedle = null;
    const lastStage = stages[stages.length - 1];
    if (lastStage === 'panjang') {
      output = 'length';
      stages.pop();
    } else {
      const byteStage = lastStage && lastStage.match(/^byte\((-?\d+)\)$/);
      if (byteStage) {
        stages.pop();
        const index = parseInteger(byteStage[1], lineNumber);
        output = `byte:${index}`;
      } else {
        const textTestStage = lastStage && lastStage.match(/^(diawali|mengandung)\((.*)\)$/);
        if (textTestStage) {
          stages.pop();
          output = textTestStage[1];
          outputNeedle = parseText(textTestStage[2], lineNumber);
        }
      }
    }

    for (const stage of stages) {
      const append = stage.match(/^gabung\((.*)\)$/);
      if (append) {
        text += parseText(append[1], lineNumber);
      } else if (stage === 'huruf_kecil') {
        text = text.replace(/[A-Z]/g, (character) => String.fromCharCode(character.charCodeAt(0) + 32));
      } else if (stage === 'huruf_besar') {
        text = text.replace(/[a-z]/g, (character) => String.fromCharCode(character.charCodeAt(0) - 32));
      } else {
        const slice = stage.match(/^potong\((-?\d+),(-?\d+)\)$/);
        if (!slice) {
          throw new Error(`line ${lineNumber}: unknown text transform "${stage}"`);
        }
        const start = parseInteger(slice[1], lineNumber);
        const length = parseInteger(slice[2], lineNumber);
        if (start < 0n || length < 0n || start + length > BigInt(text.length)) {
          throw new Error(`line ${lineNumber}: text slice is outside the literal bounds`);
        }
        text = text.slice(Number(start), Number(start + length));
      }
    }
    if (output === 'text') {
      return `    flow_print_text(${JSON.stringify(text)});`;
    }
    if (output === 'length') {
      return `    flow_print(${cInteger(BigInt(text.length))});`;
    }
    if (output === 'diawali' || output === 'mengandung') {
      const matches = output === 'diawali' ? text.startsWith(outputNeedle) : text.includes(outputNeedle);
      return `    flow_print(${matches ? '1LL' : '0LL'});`;
    }
    if (output.startsWith('byte:')) {
      const indexValue = BigInt(output.slice(5));
      if (indexValue < 0n || indexValue >= BigInt(text.length)) {
        throw new Error(`line ${lineNumber}: byte index is outside the text literal`);
      }
      const index = Number(indexValue);
      return `    flow_print(${cInteger(BigInt(text[index].charCodeAt(0)))});`;
    }
    throw new Error(`line ${lineNumber}: unsupported text output`);
  }
  const integers = parseIntegerList(parts[0], lineNumber);
  if (integers !== null) {
    if (parts.length === 3 && parts[1] === 'jumlah' && parts[2] === 'cetak') {
      const total = integers.reduce((sum, value) => {
        const next = sum + value;
        if (next < INT64_MIN || next > INT64_MAX) {
          throw new Error(`line ${lineNumber}: integer-list sum overflows signed 64-bit integer`);
        }
        return next;
      }, 0n);
      return `    flow_print(${cInteger(total)});`;
    }
    if (parts.length === 3 && parts[1] === 'panjang' && parts[2] === 'cetak') {
      return `    flow_print(${cInteger(BigInt(integers.length))});`;
    }
    if (parts.length === 3) {
      const indexStage = parts[1].match(/^byte\((-?\d+)\)$/);
      if (indexStage && parts[2] === 'cetak') {
        const index = parseInteger(indexStage[1], lineNumber);
        if (index < 0n || index >= BigInt(integers.length)) {
          throw new Error(`line ${lineNumber}: array index is outside the compile-time list`);
        }
        return `    flow_print(${cInteger(integers[Number(index)])});`;
      }
    }
    throw new Error(`line ${lineNumber}: integer-list pipelines support jumlah -> cetak, panjang -> cetak, or byte(index) -> cetak`);
  }
  if (parts[parts.length - 1] !== 'cetak') {
    throw new Error(`line ${lineNumber}: pipeline must end with cetak`);
  }
  if (parts.slice(1, -1).includes('cetak')) {
    throw new Error(`line ${lineNumber}: cetak must be the final stage`);
  }

  const value = parseInteger(parts[0], lineNumber);
  const transforms = parts.length === 2 ? [] : parts.slice(1, -1).flatMap((stage) => parseTransforms(stage, lineNumber, functions));
  const expression = emitTransforms(transforms, value, value, cInteger(value), lineNumber);
  return `    flow_print(${expression});`;
}

function transpile(source) {
  if (source.includes('\0')) {
    throw new Error('source contains a NUL byte');
  }
  const lines = source.split(/\r?\n/);
  const functions = new Map();
  const statements = [];

  const pushStatement = (statement) => {
    if (statements.length >= STATEMENT_CAP) {
      throw new Error(`expanded program exceeds ${STATEMENT_CAP} statements`);
    }
    statements.push(statement);
  };

  for (let i = 0; i < lines.length; i += 1) {
    if (Buffer.byteLength(lines[i], 'utf8') > LINE_CAP) {
      throw new Error(`line ${i + 1}: source line exceeds fixed ${LINE_CAP}-byte limit`);
    }
    const line = lines[i].trim();
    if (line === '' || line.startsWith('#')) continue;

    const declaration = line.match(/^fungsi\s+([a-z][a-z0-9_]*)\s*=\s*(.+)$/);
    if (declaration) {
      const [, name, body] = declaration;
      if (['tambah', 'kurang', 'kali', 'bagi', 'lebih_dari', 'kurang_dari', 'sama_dengan', 'beda_dengan', 'pilih', 'panjang', 'baca_byte', 'baca_lipat', 'jumlahkan', 'cetak', 'gabung', 'huruf_kecil', 'huruf_besar', 'diawali', 'mengandung'].includes(name) || functions.has(name)) {
        throw new Error(`line ${i + 1}: function name "${name}" is reserved or already defined`);
      }
      if (functions.size >= FUNCTION_CAP) {
        throw new Error(`line ${i + 1}: function table exceeds fixed limit`);
      }
      functions.set(name, parseTransforms(body, i + 1, functions));
      continue;
    }

    const unroll = line.match(/^ulang\((-?\d+)\)\s+(.+)$/);
    if (unroll) {
      const count = parseInteger(unroll[1], i + 1);
      if (count < 0n) {
        throw new Error(`line ${i + 1}: ulang count cannot be negative`);
      }
      if (count > 10000n) {
        throw new Error(`line ${i + 1}: ulang count exceeds the compile-time limit of 10000`);
      }
      for (let repeat = 0n; repeat < count; repeat += 1n) {
        pushStatement(compilePipeline(unroll[2], i + 1, functions));
      }
      continue;
    }

    pushStatement(compilePipeline(line, i + 1, functions));
  }

  const helperDefinitions = [
    ['flow_add', 'static int64_t flow_add(int64_t left, int64_t right) { return left + right; }'],
    ['flow_sub', 'static int64_t flow_sub(int64_t left, int64_t right) { return left - right; }'],
    ['flow_mul', 'static int64_t flow_mul(int64_t left, int64_t right) { return left * right; }'],
    ['flow_div', 'static int64_t flow_div(int64_t left, int64_t right) { return left / right; }'],
    ['flow_print', 'static void flow_print(int64_t value) { printf("%" PRId64 "\\n", value); }'],
    ['flow_print_text', 'static void flow_print_text(const char *value) { printf("%s\\n", value); }'],
    ['flow_read_byte', `static int64_t flow_read_byte(void) {
    int value = getchar();
    if (value == EOF) {
        fputs("error: expected one input byte\\n", stderr);
        exit(EXIT_FAILURE);
    }
    return (int64_t)value;
}`],
    ['flow_fold_sum', `static unsigned char flow_input_buffer[4096];
static int64_t flow_fold_sum(size_t count, int64_t initial) {
    size_t index;
    int64_t accumulator = initial;
    for (index = 0; index < count; index++) {
        int value = getchar();
        if (value == EOF) {
            fputs("error: input ended before baca_lipat completed\\n", stderr);
            exit(EXIT_FAILURE);
        }
        flow_input_buffer[index] = (unsigned char)value;
    }
    for (index = 0; index < count; index++) {
        accumulator += (int64_t)flow_input_buffer[index];
    }
    return accumulator;
}`],
  ];
  const codeStatements = statements.map((statement) =>
    statement.replace(/"(?:\\.|[^"\\])*"/g, '""'));
  const helpers = helperDefinitions
    .filter(([name]) => codeStatements.some((statement) => statement.includes(`${name}(`)))
    .map(([, definition]) => definition);

  return `#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
${helpers.join('\n')}

int main(void) {
${statements.join('\n')}
    return 0;
}
`;
}

function main(args) {
  if (args.length === 1 && (args[0] === '--help' || args[0] === '-h')) {
    console.log('Usage: node transpiler.js <input.flow> -o <output.c>');
    console.log('       node transpiler.js --help');
    return;
  }
  if (args.length !== 3 || args[1] !== '-o') {
    console.error('Usage: node transpiler.js <input.flow> -o <output.c>');
    process.exitCode = 2;
    return;
  }

  const inputPath = args[0];
  const outputPath = args[2];
  try {
    const inputStat = fs.statSync(inputPath);
    let outputStat = null;
    try {
      outputStat = fs.statSync(outputPath);
    } catch {
      outputStat = null;
    }
    if (outputStat && outputStat.dev === inputStat.dev && outputStat.ino === inputStat.ino) {
      fail(`${path.basename(outputPath)}: refusing to overwrite the input file`);
      return;
    }
    const output = transpile(fs.readFileSync(inputPath, 'utf8'));
    fs.writeFileSync(outputPath, output, { encoding: 'utf8', flag: 'w' });
  } catch (error) {
    fail(`${path.basename(inputPath)}: ${error.message}`);
  }
}

if (require.main === module) {
  main(process.argv.slice(2));
}

module.exports = { transpile };
