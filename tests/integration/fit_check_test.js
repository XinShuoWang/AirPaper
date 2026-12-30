// Run the worksheet calculations without a DOM or external packages.
const {readFileSync} = require("node:fs");
const {join} = require("node:path");
const assert = require("node:assert/strict");
const html = readFileSync(join(__dirname, "../../hardware/enclosure/fit-check.html"), "utf8");
const app = html.split("<script>")[1].split("</script>")[0];
const scope = {};
const control = () => ({append(){}, replaceChildren(){}, validity:{valid:true}});
const elements = {};
const document = {
  createElement: control,
  getElementById: id => elements[id] ??= control(),
  addEventListener(){}
};
new Function("document", "scope", app + "\nObject.assign(scope, {fields,margins,update});")(document, scope);
const sample = Object.fromEntries(Object.values(scope.fields).flat().map(([key,,model])=>[key,model]));
function check(values, group, row, expected, warn) {
  const [label, value, warning] = scope.margins({...sample,...values})[group][row];
  assert(Math.abs(value-expected)<0.0005, label+" "+value);
  assert.equal(warning,warn,label);
}
assert.match(elements.summary.textContent,/含假设/);
check({}, "bend", 0, 1.52, false);
check({}, "bend", 1, 2, false);
check({}, "bend", 2, 1.19, false);
check({limit:1.6}, "bend", 0, 1.52, true);
check({C:2.4}, "bend", 2, -1.593, true);
check({C:8}, "bend", 1, 1.983, true);
check({w:57.65}, "clearance", 0, -0.075, true);
check({h:28.29}, "clearance", 0, 0, true);
check({w:57.40,h:28.19}, "clearance", 0, 0.05, true);
check({a:7}, "clearance", 2, -0.30, true);
check({bow:2}, "clearance", 3, -1, true);
check({solder:1.1}, "clearance", 4, -0.1, true);
check({}, "usb", 0, 0.50, false);
check({j2:21}, "usb", 1, -0.53, true);
check({z:3.8}, "usb", 0, -0.10, true);
elements.C.value="2.4";
elements.C.valueAsNumber=2.4;
scope.update();
assert.match(elements.summary.textContent,/1 项复核/);
console.log("R1 worksheet: nominal margins, short and long overlap, bend, bow, stops, antenna, solder and USB checked");
