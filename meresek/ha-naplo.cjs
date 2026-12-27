// A file:// oldal nem olvashatja be fetch-csel a mellette levo HA-exportot.
const fs = require('node:fs');
const path = require('node:path');

const fields = new Map([
  ['sensor.fireplace_exhaust_gas_temperature', 'gas'],
  ['sensor.tech_boiler_controller_measured_boiler_temperature', 'water'],
  ['sensor.tech_boiler_controller_boiler_set_temperature', 'applied'],
  ['sensor.tech_boiler_controller_blower_fan_speed', 'fan'],
  ['number.heating_fireplace_fustgaz_celertek', 'target'],
  ['binary_sensor.tech_boiler_fire', 'fire'],
  ['binary_sensor.tech_boiler_controller_buffer_pump', 'buffer'],
  ['binary_sensor.tech_boiler_controller_dhw_pump', 'dhw'],
  ['sensor.heating_fireplace_kazan_arnyek_dontes_oka', 'reason'],
  ['sensor.heating_fireplace_kazan_arnyek_egesi_trend', 'burnTrend']
]);
if (process.argv.length > 2 && (process.argv.length !== 3 || process.argv[2] !== '--delutan'))
  throw Error('Usage: node ha-naplo.cjs [--delutan]');
const afternoon = process.argv[2] === '--delutan';
const source = afternoon ? 'history (2).csv' : 'history (1).csv';
const destination = afternoon ? 'december-24-delutan.js' : 'december-23-24.js';
const variable = afternoon ? 'decemberAfternoon' : 'decemberHistory';
const csv = fs.readFileSync(path.join(__dirname, '..', source), 'utf8');
const [header, ...lines] = csv.trim().split(/\r?\n/);
if (header !== 'entity_id,state,last_changed') throw Error('Unexpected HA export header');

const changes = new Map();
for (const [i, line] of lines.entries()) {
  const [id, raw, iso, extra] = line.split(',');
  const field = fields.get(id);
  const at = Date.parse(iso);
  const numeric = ['gas', 'water', 'applied', 'fan', 'target'].includes(field);
  const value = ['unavailable', 'unknown'].includes(raw) ? null : numeric ? Number(raw) : raw;
  if (!field || !raw || extra !== undefined || !Number.isFinite(at) || Number.isNaN(value))
    throw Error(`Invalid HA record at line ${i + 2}`);
  if (!changes.has(at)) changes.set(at, {});
  const update = changes.get(at);
  if (field in update) throw Error(`Duplicate HA update at line ${i + 2}`);
  update[field] = value;
}
const events = [...changes].sort(([a], [b]) => a - b);
if (!events.length || Object.keys(events[0][1]).length !== fields.size)
  throw Error('Missing initial HA state');
const output = `// ${source} | ha-naplo.cjs | UTC ms\nconst ${variable} = [\n${
  events.map(event => JSON.stringify(event)).join(',\n')
}\n];\n`;
fs.writeFileSync(path.join(__dirname, destination), output);
console.log(`${lines.length} changes at ${events.length} timestamps`);
