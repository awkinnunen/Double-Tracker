function (event, funcs) {
    const data = event.data;
    if (event.type === "change") {
        if (data.update) data.update(event.symbol, event.value);
        return;
    }
    if (event.type !== "start") return;
    const initSpectrum = __STEREO_JS__;
    initSpectrum(event, funcs);
    const root = event.icon.find(".dt-face")[0];
    const q = sel => root.querySelector(sel);
    const defs = __KNOBS__;
    const knobs = {}, values = {};
    const units = {ms:"ms",pc:"%",db:"dB",cent:"ct"};
    const flag = q(".dt-mono"), enable = q(".dt-enable");
    const slots = new Array(__SLOTS__).fill(0);
    const lanes = [q(".dt-dry").children,q(".dt-extra").children];
    const writer = q(".dt-write");
    const painted = new Array(slots.length).fill(-1);
    const columnWidth = 480/slots.length;
    let cursor = 0, corr = 0, off = false, drawQueued = false;

    // One fixed screen column per DSP ring slot, three 6 ms peak pairs per
    // column. The head marks the next write. It never shifts old peaks.
    function paintColumn(index,word) {
        const step=columnWidth/3, w=(step*.41).toFixed(1);
        for (let c=0; c<2; ++c) {
            const y=24+48*c;
            let path="";
            for (let i=0; i<3; ++i) {
                const value=(word >> (20-i*8-c*4)) & 15;
                if (!value) continue;
                const x=index*columnWidth+(i+.5)*step;
                const h=Math.min(22,value*value*.14+value*.32).toFixed(1);
                path+="M"+x+","+(y-h)+"q"+w+",0 "+w+","+h+"t-"+w+","+h
                    +"q-"+w+",0 -"+w+",-"+h+"t"+w+",-"+h+"Z";
            }
            lanes[c][index].setAttribute("d",path);
        }
    }
    function draw() {
        drawQueued = false;
        let signal = false;
        for (let j=0; j<slots.length; ++j) {
            const word = off ? 0 : slots[j];
            if (word) signal = true;
            if (word===painted[j]) continue;
            paintColumn(j,word);
            painted[j]=word;
        }
        writer.setAttribute("visibility",signal?"visible":"hidden");
        writer.setAttribute("transform","translate("+Math.max(3,cursor*columnWidth)+" 0)");
        const marker = q(".dt-bar span");
        marker.style.left = (50+50*corr)+"%";
        marker.style.opacity = signal ? "1" : "0";
        q(".dt-value").textContent = signal ? (corr>0?"+":"")+corr.toFixed(2) : "–";
    }
    function schedule() {
        if (!drawQueued) { drawQueued=true; requestAnimationFrame(draw); }
    }
    function setDial(key,v) {
        const {control,lo,hi,unit} = knobs[key];
        v = Math.max(lo,Math.min(hi,v));
        const sign = ["variation","detune"].includes(key) ? "±" : key==="output" && v>0 ? "+" : "";
        const label = key==="mix" ? (100-Math.round(v))+":"+Math.round(v) :
            sign+v.toFixed(key==="output"||Math.abs(v-Math.round(v))>.01 ? 1:0)+" "+unit;
        values[key]=v;
        const part = (v-lo)/(hi-lo);
        control.querySelector(".dt-sweep").setAttribute("stroke-dasharray",(100*part)+" 100");
        control.querySelector(".dt-wheel").style.setProperty("--angle",(part*252-126)+"deg");
        control.querySelector("output").textContent=label;
        control.setAttribute("aria-valuenow",v);
        control.setAttribute("aria-valuetext",key==="mix" ?
            (100-Math.round(v))+"% original, "+Math.round(v)+"% double" : label);
    }
    function change(key,n) {
        if (!Number.isFinite(n)) return;
        if (Object.prototype.hasOwnProperty.call(knobs,key)) setDial(key,n);
        else if (key===":bypass") {
            off = n>=.5;
            root.classList.toggle("dt-off",off);
            enable.setAttribute("aria-pressed",String(!off));
            data.setBypass(off);
            if (off) { slots.fill(0); corr=0; }
            schedule();
        } else if (key==="mono_check") flag.setAttribute("aria-pressed",String(n>=.5));
        else if (key==="head") { cursor=Math.round(n)%slots.length; schedule(); }
        else if (key==="correlation") { corr=Math.max(-1,Math.min(1,n)); schedule(); }
        else if (/^trace_\d+$/.test(key)) { slots[Number(key.slice(6))]=Math.round(n); schedule(); }
        else data.setStereo(key,n);
    }
    data.update = change;
    function send(key,n) {
        change(key,n);
        funcs.set_port_value(key,n);
    }
    function isolate(control) {
        ["mousedown","touchstart","pointerdown","click","dblclick"].forEach(type=>
            control.addEventListener(type,e=>e.stopPropagation()));
    }
    for (const [key,label,lo,init,hi,unit,step] of defs) {
        const control = q('[data-knob="'+key+'"]');
        knobs[key]={control,lo,hi,unit:units[unit]};
        if (key==="mix") control.title="Original : Double. "+control.title;
        setDial(key,init);
        isolate(control);
        function adjust(n) {
            const v=Math.max(lo,Math.min(hi,Math.round(n/step)*step));
            if (Math.abs(v-values[key])>1e-5) send(key,v);
        }
        let drag;
        control.onpointerdown=e=>{
            if (drag || e.button!==0) return;
            e.preventDefault();
            control.focus({preventScroll:true});
            drag={id:e.pointerId,y:e.clientY,value:values[key]};
            control.setPointerCapture(e.pointerId);
        };
        control.onpointermove=e=>{
            if (!drag || drag.id!==e.pointerId) return;
            adjust(drag.value+(hi-lo)*(drag.y-e.clientY)/(e.shiftKey?1200:150));
        };
        control.onpointerup=control.onpointercancel=control.onlostpointercapture=e=>{
            if (drag && drag.id===e.pointerId) drag=null;
        };
        control.ondblclick=()=>adjust(init);
        function nudge(sign,fine) {
            adjust(values[key]+sign*(fine?step:Math.max(step,Math.round((hi-lo)/60))));
        }
        control.onwheel=e=>{
            if (e.ctrlKey || !e.deltaY) return;
            e.preventDefault(); e.stopPropagation();
            nudge(-Math.sign(e.deltaY),e.shiftKey);
        };
        control.onkeydown=e=>{
            if (e.key==="Home") adjust(lo);
            else if (e.key==="End") adjust(hi);
            else if (["ArrowRight","ArrowUp"].includes(e.key)) nudge(1,e.shiftKey);
            else if (["ArrowLeft","ArrowDown"].includes(e.key)) nudge(-1,e.shiftKey);
            else return;
            e.stopPropagation(); e.preventDefault();
        };
    }
    isolate(flag);
    let held=false;
    function hold() {
        if (held) return;
        held=true;
        window.addEventListener("blur",release);
        send("mono_check",1);
    }
    function release() {
        if (!held) return;
        held=false;
        window.removeEventListener("blur",release);
        send("mono_check",0);
    }
    flag.onpointerdown=e=>{
        if (e.button!==0 || held) return;
        e.preventDefault();
        flag.setPointerCapture(e.pointerId);
        hold();
    };
    flag.onpointerup=flag.onpointercancel=flag.onlostpointercapture=flag.onblur=release;
    flag.onkeydown=flag.onkeyup=e=>{
        if (![" ","Enter"].includes(e.key)) return;
        e.preventDefault();e.stopPropagation();
        if (e.type==="keydown") hold(); else release();
    };
    event.ports.forEach(p=>change(p.symbol,p.value));
    draw();
}
