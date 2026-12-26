function (event, funcs) {
    const data = event.data;
    if (event.type === "change" && data.setStereo) {
        data.setStereo(event.symbol, event.value);
        return;
    }
    if (event.type !== "start") return;
    const split = event.icon.find(".dt-split")[0];
    const root = split.parentElement, rail = split.querySelector(".dt-scale");
    const pot = root.querySelector(".dt-pot");
    const reading = root.querySelector(".dt-fix-label output");
    const [fullMix, hfMix] = root.querySelectorAll(".dt-channels output");
    const grips = Array.from(rail.querySelectorAll(".dt-grip"));
    const outputs = split.querySelectorAll("output");
    const defaults = __STEREO_DEFAULTS__;
    const values = {...defaults};
    // The two off positions sit outside the logarithmic 40 Hz – 16 kHz scale.
    const edge = .06, bassOff = 0, hfOff = 20000;
    const at = hz => hz === bassOff ? 0 : hz === hfOff ? 1 :
        edge + (1 - 2*edge) * Math.log(hz/40) / Math.log(400);
    function frequency(x) {
        if (x < edge/2) return bassOff;
        if (x > 1-edge/2) return hfOff;
        return Math.max(40, Math.min(16000, 40 * Math.pow(400,(x-edge)/(1-2*edge))));
    }
    const ratio = n => (100-Math.round(n))+":"+Math.round(n);
    function limit(key,n) {
        if (key === "mix") return Math.max(0, Math.min(100,n));
        if (key === "bass_hz") return n <= 0 ? bassOff : Math.max(40,Math.min(400,Math.round(n)));
        if (key === "hf_hz") return n >= hfOff ? hfOff : Math.min(16000,Math.max(2000,Math.round(n)));
        return Math.max(0, Math.min(12, Math.round(n*10)/10));
    }
    const ticks = pot.querySelector(".dt-ticks");
    for (let i=0; i<=12; i++) {
        const tick = document.createElementNS("http://www.w3.org/2000/svg","path");
        tick.setAttribute("d", i%3 ? "M 100 8 V 1" : "M 100 10 V 0");
        tick.setAttribute("transform","rotate("+(i*20-120)+" 100 91)");
        ticks.appendChild(tick);
    }
    let drag;
    function draw() {
        const bypass = root.classList.contains("dt-bypass");
        const off = values.hf_hz === hfOff;
        root.classList.toggle("dt-hf-off",off);
        root.classList.toggle("dt-bass-off",values.bass_hz === bassOff);
        grips.forEach((g,i) => {
            const hz = values[g.dataset.port];
            const label = hz === bassOff || hz === hfOff ? "Off" :
                i ? (hz % 1000 ? hz/1000 : (hz/1000).toFixed(1)) + " kHz" : hz + " Hz";
            rail.style.setProperty(i ? "--hi" : "--lo", at(hz)*100 + "%");
            g.setAttribute("aria-valuenow", hz);
            g.setAttribute("aria-valuetext", label);
            outputs[i].textContent = label;
        });
        const wet = bypass ? 0 : values.mix;
        const fade = values.hf_fix/12;
        reading.textContent = Math.round(100*fade) + "%";
        fullMix.textContent = ratio(wet);
        hfMix.textContent = ratio(wet*(off ? 1 : 1-fade));
        pot.style.setProperty("--angle", (values.hf_fix*20-120)+"deg");
        pot.querySelector(".dt-arc").setAttribute("stroke-dasharray",values.hf_fix+" 12");
        pot.setAttribute("aria-valuenow", values.hf_fix);
        pot.setAttribute("aria-valuetext",off ? "Off" : reading.textContent+" fade, high mix "+hfMix.textContent);
        for (const control of [...grips,pot]) {
            const locked = control === pot && off;
            control.tabIndex = locked ? -1 : 0;
            control.setAttribute("aria-disabled", String(locked));
        }
    }
    data.setStereo = (key,n) => {
        if (!Object.hasOwnProperty.call(values,key) || !Number.isFinite(n)) return;
        const next = limit(key,n);
        if (values[key] === next) return;
        values[key] = next;
        draw();
    };
    data.setBypass = value => {
        if (root.classList.contains("dt-bypass") === value) return;
        root.classList.toggle("dt-bypass", value);
        draw();
    };
    function tune(control,n) {
        if (control.getAttribute("aria-disabled") === "true") return;
        const key = control.dataset.port, next = limit(key,n);
        if (values[key] === next) return;
        data.setStereo(key,next);
        funcs.set_port_value(key,next);
    }
    [bassOff,40,80,120,defaults.bass_hz,400,700,1000,2000,4000,defaults.hf_hz,10000,16000,hfOff].forEach(hz => {
        const tick = document.createElement("i");
        tick.style.left = 100 * at(hz) + "%";
        tick.textContent = hz === bassOff || hz === hfOff ? "Off" : hz >= 1000 ? hz / 1000 + "k" : hz;
        if ([80,700,10000,4000].includes(hz)) tick.dataset.minor = "";
        if ([40,120,2000,4000,16000].includes(hz)) tick.dataset.small = "";
        if (hz === defaults.bass_hz || hz === defaults.hf_hz) {
            tick.className = hz === defaults.bass_hz ? "dt-low" : "dt-high";
        }
        rail.appendChild(tick);
    });
    [...grips,pot].forEach(g => {
        if (g !== pot) g.title = (g === grips[0] ? "Far left" : "Far right") + " turns off this band. Double-click to reset.";
        function step(fine,dir) {
            const n = values[g.dataset.port];
            if (g === pot) return tune(g,n + dir * (fine ? .1 : .5));
            if (g === grips[0] && n <= 40) return tune(g,dir < 0 ? bassOff : n === bassOff ? 40 : 41);
            if (g === grips[1] && n >= 16000) return tune(g,dir > 0 ? hfOff : n === hfOff ? 16000 : (fine ? 15999 : 15840));
            tune(g,n + dir * (fine ? 1 : Math.max(1, Math.round(n*.01))));
        }
        g.onkeydown = e => {
            if (e.key === "Home") tune(g,+g.getAttribute("aria-valuemin"));
            else if (e.key === "End") tune(g,+g.getAttribute("aria-valuemax"));
            else if (["ArrowRight","ArrowUp"].includes(e.key)) step(e.shiftKey,1);
            else if (["ArrowLeft","ArrowDown"].includes(e.key)) step(e.shiftKey,-1);
            else return;
            e.preventDefault(); e.stopPropagation();
        };
        g.onwheel = e => {
            if (e.ctrlKey || !e.deltaY) return;
            e.preventDefault(); e.stopPropagation();
            step(e.shiftKey,-Math.sign(e.deltaY));
        };
        g.ondblclick = () => tune(g,defaults[g.dataset.port]);
    });
    ["touchstart","mousedown","pointerdown","click","dblclick"].forEach(type =>
        root.addEventListener(type,e => e.stopPropagation()));
    function begin(e,g,start) {
        e.preventDefault();
        g.focus({preventScroll:true});
        drag = {g, id:e.pointerId, x:e.clientX, y:e.clientY, start};
        g.setPointerCapture(e.pointerId);
    }
    rail.onpointerdown = e => {
        if (e.button !== 0 || drag) return;
        const rect = rail.getBoundingClientRect(), x = (e.clientX-rect.left)/rect.width;
        const g = grips.includes(e.target) ? e.target : grips[x < at(Math.sqrt(400*2000)) ? 0 : 1];
        if (g.getAttribute("aria-disabled") === "true") return;
        if (g !== e.target && !e.shiftKey) tune(g,frequency(x));
        begin(e,g,at(values[g.dataset.port]));
        drag.width = rect.width;
    };
    pot.onpointerdown = e => {
        if (e.button !== 0 || drag || pot.getAttribute("aria-disabled") === "true") return;
        begin(e,pot,values.hf_fix);
        drag.height = Math.max(120,pot.getBoundingClientRect().height);
    };
    root.onpointermove = e => {
        if (!drag || drag.id !== e.pointerId) return;
        const precision = e.shiftKey ? 8 : 1;
        if (drag.g === pot) {
            tune(pot,drag.start + 12*(drag.y-e.clientY)/drag.height/precision);
        } else {
            tune(drag.g,frequency(drag.start + (e.clientX-drag.x)/drag.width/precision));
        }
    };
    root.onpointerup = root.onpointercancel = root.onlostpointercapture = e => {
        if (drag && drag.id === e.pointerId) drag = null;
    };
    event.ports.forEach(p => data.setStereo(p.symbol,p.value));
    draw();
}
