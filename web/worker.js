// Render again with the same performance when a control changes.
function renderWorker() {
    const bytes=encoded=>Uint8Array.from(atob(encoded),ch=>ch.charCodeAt(0));
    const api=new WebAssembly.Instance(new WebAssembly.Module(bytes('__WASM__'))).exports;
    api._initialize();
    const guitar=bytes('__GUITAR__'), bass=bytes('__DRY__');
    const tracks=[Float32Array.from({length:guitar.length/3},(_,j)=>{
        const i=j*3;
        return ((guitar[i]<<8)|(guitar[i+1]<<16)|(guitar[i+2]<<24))/2147483648;
    }),new Float32Array(bass.buffer)];
    const controls=__CONTROL_KEYS__;
    let previous;
    self.onmessage=({data})=>{
        const track=tracks[data.track];
        const n=track.length;
        if(!n||n>384000||n%768)throw Error('Invalid loop');
        if(track!==previous){
            new Float32Array(api.memory.buffer,api.input(),n).set(track);
            previous=track;
        }
        const values=new Float32Array(api.memory.buffer,api.controls(),controls.length);
        controls.forEach((key,i)=>values[i]=data[key]);
        const ptr=api.render(n,data.seed);
        if(!ptr)throw Error('Could not instantiate Double Tracker');
        const result=new Float32Array(api.memory.buffer,ptr,2*n+n/768*__METER_COUNT__).slice();
        self.postMessage(result,[result.buffer]);
    };
}
let worker;
function renderAudio(settings) {
    return new Promise((resolve,reject)=>{
        if(!worker){
            const source='('+renderWorker.toString()+')();';
            const url=URL.createObjectURL(new Blob([source],{type:'text/javascript'}));
            try { worker=new Worker(url); }
            finally { URL.revokeObjectURL(url); }
        }
        worker.onmessage=event=>resolve(event.data);
        worker.onerror=event=>{
            worker.terminate();
            worker=null;
            reject(Error(event.message));
        };
        worker.postMessage(settings);
    });
}
