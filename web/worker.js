// The preview sends one render at a time and coalesces changes while rendering.
function renderWorker() {
    const bytes=encoded=>Uint8Array.from(atob(encoded),ch=>ch.charCodeAt(0));
    const api=new WebAssembly.Instance(new WebAssembly.Module(bytes('__WASM__'))).exports;
    api._initialize();
    new Uint8Array(api.memory.buffer,api.input(),4*192000).set(bytes('__DRY__'));
    const controls=__CONTROL_KEYS__;
    const count=2*192000+250*__METER_COUNT__;
    self.onmessage=({data})=>{
        const values=new Float32Array(api.memory.buffer,api.controls(),controls.length);
        controls.forEach((key,i)=>values[i]=data[key]);
        const ptr=api.render();
        if(!ptr)throw Error('Could not instantiate Double Tracker');
        const result=new Float32Array(api.memory.buffer,ptr,count).slice();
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
