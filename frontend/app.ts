interface Process {
    pid: number;
    name: string;
    user: string;
    cpu: number;
    mem: number;
    rss_kb: number;
}

interface Memory {
    total_kb: number;
    used_kb: number;
    free_kb: number;
    swap_total_kb: number;
    swap_used_kb: number;
}

interface Stats {
    cpu: number;
    disk: number;
    memory: Memory;
    processes: Process[];
}

function fmtSize(kb: number): string {
    if (kb >= 1024 * 1024) return (kb / 1024 / 1024).toFixed(2) + " GB";
    if (kb >= 1024) return (kb / 1024).toFixed(1) + " MB";
    return kb + " KB";
}

function el(id: string): HTMLElement {
    return document.getElementById(id) as HTMLElement;
}

async function update(): Promise<void> {
    const res = await fetch("/api/stats");
    const s: Stats = await res.json();
    el("cpu-bar").style.width = s.cpu.toFixed(1) + "%";
    el("cpu-text").textContent = s.cpu.toFixed(1) + "%";
    const memPct = s.memory.total_kb > 0 ? 100 * s.memory.used_kb / s.memory.total_kb : 0;
    el("mem-bar").style.width = memPct.toFixed(1) + "%";
    el("mem-text").textContent = fmtSize(s.memory.used_kb) + " / " + fmtSize(s.memory.total_kb) + " (" + memPct.toFixed(1) + "%)";
    el("swap-text").textContent = "Swap: " + fmtSize(s.memory.swap_used_kb) + " / " + fmtSize(s.memory.swap_total_kb);
    el("disk-bar").style.width = s.disk.toFixed(1) + "%";
    el("disk-text").textContent = s.disk.toFixed(1) + "%";
    const top = s.processes.sort((a, b) => b.cpu - a.cpu).slice(0, 30);
    el("proc-tbody").innerHTML = top.map(p =>
        "<tr>" +
            "<td class=\"num\">" + p.pid + "</td>" +
            "<td>" + p.user + "</td>" +
            "<td>" + p.name + "</td>" +
            "<td class=\"num\">" + p.cpu.toFixed(1) + "</td>" +
            "<td class=\"num\">" + p.mem.toFixed(1) + "</td>" +
            "<td class=\"num\">" + fmtSize(p.rss_kb) + "</td>" +
        "</tr>"
    ).join("");
}

update();
setInterval(update, 1000);
