// UX-01 fixture. Integer grams and millilitres keep capacity checks exact.
const containers = [
  { name: "Player Rig", grams: 4000, ml: 4500 },
  { name: "Backpack", grams: 14000, ml: 22000 },
  { name: "Pouch", grams: 600, ml: 1000 },
];

function load(items) {
  return items.reduce((sum, item) => ({
    grams: sum.grams + item.grams, ml: sum.ml + item.ml,
  }), { grams: 0, ml: 0 });
}

// Only the command layer changes physical state. Slots reference item IDs.
export function createInventory() {
  const items = [
    { id: 1, name: "Torch", grams: 250, ml: 300, location: 0 },
    { id: 2, name: "Canteen", grams: 1100, ml: 1200, location: 0 },
    { id: 3, name: "Blanket", grams: 850, ml: 4200, location: 1 },
    { id: 4, name: "Tool kit", grams: 3100, ml: 1600, location: 1 },
    { id: 5, name: "Rations", grams: 400, ml: 550, location: 1 },
    { id: 6, name: "Bandage", grams: 50, ml: 150, location: 2 },
    { id: 7, name: "Compass", grams: 100, ml: 100, location: 2 },
  ];
  const slots = [1, 6, null, null];
  const contents = index => items.filter(item => item.location === index);

  function view() {
    return {
      items: items.map(item => ({ ...item })),
      containers: containers.map((bag, i) => ({ ...bag, used: load(contents(i)) })),
      slots: [...slots], used: load(items), capacity: load(containers),
    };
  }

  function transfer(id, to) {
    const item = items.find(entry => entry.id === id);
    if (!item || !Number.isInteger(to) || !containers[to]) return "Invalid transfer.";
    if (item.location === to) return "Already in this container.";
    const used = load(contents(to));
    if (used.grams + item.grams > containers[to].grams) return "Weight limit exceeded.";
    if (used.ml + item.ml > containers[to].ml) return "Volume limit exceeded.";
    item.location = to;
    return null;
  }

  function assign(id, number) {
    if (!Number.isInteger(number) || number < 1 || number > 4) return "Invalid slot.";
    if (id !== null && !items.some(item => item.id === id)) return "Unknown item.";
    const previous = slots.indexOf(id);
    if (previous >= 0) slots[previous] = null;
    slots[number - 1] = id;
    return null;
  }
  return { view, transfer, assign };
}

const format = units => String(units / 1000);
const amount = (used, max, unit) => `${format(used)} / ${format(max)} ${unit}`;

function button(label, action) {
  const element = document.createElement("button");
  element.textContent = label;
  element.onclick = action;
  return element;
}

export function isInventoryShortcut(event, focus, canvas) {
  if (event.ctrlKey || event.altKey || event.metaKey || event.shiftKey) return false;
  if (event.key === "Tab") return focus === canvas;
  return event.key.toLowerCase() === "i" && !focus?.isContentEditable &&
    !["SELECT", "INPUT", "TEXTAREA"].includes(focus?.tagName);
}

export function mountInventory() {
  const inventory = createInventory();
  const canvas = document.querySelector("#world");
  const dialog = document.querySelector("#inventory");
  const feedback = dialog.querySelector("#feedback");
  const power = dialog.querySelector("#power");
  const modules = dialog.querySelector("#modules");
  let selected = null;

  function updatePower() {
    const offline = power.valueAsNumber === 0;
    dialog.querySelector("#charge").value = power.value + "%";
    modules.classList.toggle("offline", offline);
    for (const status of modules.querySelectorAll("b")) {
      status.textContent = offline ? "Offline" : "Online";
    }
  }

  function complete(error, message) {
    if (!error) selected = null;
    feedback.textContent = error || message;
    render();
  }

  function render() {
    const { items, containers, slots, used, capacity } = inventory.view();
    const focus = document.activeElement?.id;
    const active = items.find(item => item.id === selected);
    for (const [label, key, unit] of [["weight", "grams", "kg"], ["volume", "ml", "L"]]) {
      dialog.querySelector("#" + label).value = amount(used[key], capacity[key], unit);
      const bar = dialog.querySelector("#" + label + "-bar");
      bar.max = capacity[key];
      bar.value = used[key];
    }
    const bags = containers.map((bag, index) => {
      const section = document.createElement("section");
      section.className = "container";
      const title = document.createElement("h3");
      title.textContent = bag.name;
      const stats = document.createElement("div");
      stats.className = "load";
      stats.textContent = amount(bag.used.grams, bag.grams, "kg") + " · " +
        amount(bag.used.ml, bag.ml, "L");
      const move = button("Move here", () => {
        complete(inventory.transfer(selected, index), `${active.name} moved to ${bag.name}.`);
      });
      move.id = "move-" + index;
      move.setAttribute("aria-label", "Move to " + bag.name);
      move.disabled = !active || active.location === index;
      section.append(title, stats, move);
      for (const item of items.filter(entry => entry.location === index)) {
        const row = button(item.name, () => {
          selected = item.id === selected ? null : item.id;
          feedback.textContent = selected
            ? `${item.name} selected. Choose Move here or a quick slot.`
            : "Select an item to move or assign it.";
          render();
        });
        row.id = "item-" + item.id;
        row.className = "item";
        row.setAttribute("aria-pressed", String(item.id === selected));
        const size = document.createElement("span");
        size.textContent = `${format(item.grams)} kg · ${format(item.ml)} L`;
        row.append(size);
        section.append(row);
      }
      return section;
    });
    dialog.querySelector("#containers").replaceChildren(...bags);
    dialog.querySelector("#slots").replaceChildren(...slots.map((id, i) => {
      const name = items.find(item => item.id === id)?.name;
      const slot = button(name || "Empty", () => {
        complete(inventory.assign(selected, i + 1), active
          ? `${active.name} assigned to slot ${i + 1}.` : `Slot ${i + 1} cleared.`);
      });
      slot.id = "slot-" + (i + 1);
      slot.title = active ? "Assign " + active.name : "Clear slot";
      slot.disabled = !active && !id;
      const key = document.createElement("kbd");
      key.textContent = i + 1;
      slot.prepend(key);
      return slot;
    }));
    if (focus) document.getElementById(focus)?.focus({ preventScroll: true });
  }

  function toggle() {
    if (dialog.open) dialog.close();
    else dialog.showModal();
  }
  document.querySelector("#hud").onclick = toggle;
  dialog.querySelector("#close").onclick = toggle;
  document.addEventListener("keydown", event => {
    if (!isInventoryShortcut(event, document.activeElement, canvas)) return;
    event.preventDefault();
    if (!event.repeat) toggle();
  });
  power.oninput = updatePower;
  updatePower();
  render();
}
