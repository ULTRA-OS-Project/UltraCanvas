// The storage plans as the UltraStore sells them at this moment, as a table in
// the published terms of service of ChatCube: put this script on the page and
// it fills <div id="storage-plans" data-lang="en"> (or "de"). The free amount,
// the plans and the prices are the operator's to change in the store, so none
// of them is written here. Does the store not answer, or sell nothing yet, the
// place stays empty: the text above it links to the store's own page.
(async function () {
    const place = document.getElementById("storage-plans");
    if (!place) return;
    const german = place.dataset.lang === "de";
    const words = german
        ? { plan: "Tarif", size: "Speicher insgesamt", monthly: "pro Monat", yearly: "pro Jahr", free: "Kostenlos",
            note: "Aktueller Stand aus dem UltraStore, Preise inkl. MwSt. Maßgeblich ist, was der Store bei der Bestellung zeigt." }
        : { plan: "Plan", size: "Storage in all", monthly: "per month", yearly: "per year", free: "Free",
            note: "As the UltraStore offers it now, prices including VAT. What the store shows when you order is what counts." };
    let store;
    try {
        const response = await fetch("https://store.ultraos.eu/v1/storage/plans", { cache: "no-store" });
        if (!response.ok) return;
        store = await response.json();
    } catch { return; }
    if (!store.connected) return;

    const locale = german ? "de-DE" : "en-IE";
    const size = (bytes) => {
        const gigabytes = bytes / 1024 ** 3;
        const terabytes = gigabytes >= 1024;
        return (terabytes ? gigabytes / 1024 : gigabytes).toLocaleString(locale, { maximumFractionDigits: 2 }) +
            (terabytes ? " TB" : " GB");
    };
    const price = (amount) => amount === undefined ? "–"
        : new Intl.NumberFormat(locale, { style: "currency", currency: store.currency }).format(Number(amount));
    // Only the periods some plan is sold for have a column.
    const periods = ["monthly", "yearly"].filter((period) => store.plans.some((plan) => plan[period] !== undefined));

    const table = document.createElement("table");
    const row = (cells, tag) => {
        const line = table.insertRow();
        for (const text of cells) line.appendChild(document.createElement(tag)).textContent = text;
    };
    row([words.plan, words.size, ...periods.map((period) => words[period])], "th");
    row([words.free, size(store.free_bytes), ...periods.map(() => price(0))], "td");
    for (const plan of store.plans) row([plan.name, size(plan.bytes), ...periods.map((period) => price(plan[period]))], "td");
    const note = document.createElement("p");
    note.textContent = words.note;
    place.replaceChildren(table, note);
})();
