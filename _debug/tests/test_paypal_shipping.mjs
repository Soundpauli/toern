// Exercise the actual inline shop integration with PayPal's client-side callback contract.
// No network requests or real orders are made.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import vm from 'node:vm';

const html=readFileSync(new URL('../../website/index.html',import.meta.url),'utf8');
const start=html.indexOf('(function() {',html.indexOf('<!-- PayPal JS SDK:'));
const script=html.slice(start,html.indexOf('// Datenschutz toggle',start));
assert(start>=0);
const buttons=new Map();
const nodes=new Map(['pcb-offer','paypal-pcb-container','paypal-button-container'].map(id=>[id,{
    open:true,dataset:{},style:{},addEventListener(){}
}]));
const context=vm.createContext({
    console,Promise,setTimeout,
    document:{getElementById:id=>nodes.get(id)||null,querySelectorAll:()=>[]},
    fetch:async url=>({ok:true,json:async()=>url.includes('get_shop_status')?{sold_out:false}:[]}),
    paypal:{Buttons:options=>({render:selector=>{buttons.set(selector,options);return Promise.resolve();}})}
});
vm.runInContext(script,context);
// Allow shop-status/pricing Promise chains to finish and mount both products.
await new Promise(resolve=>setImmediate(resolve));
assert.equal(buttons.size,2);
for(const [selector,product] of [['#paypal-button-container',449],['#paypal-pcb-container',99]]){
    const options=buttons.get(selector);
    assert.equal(typeof options.onShippingChange,'function');
    assert.equal(options.onShippingAddressChange,undefined,'must not mix incompatible callback contracts');
    let patches=0,rejections=0;
    const actions={reject:()=>{rejections++;return Promise.resolve();},order:{patch:changes=>{
        patches++;
        assert.equal(changes.length,1);
        assert.equal(changes[0].path,"/purchase_units/@reference_id=='default'/amount");
        const amount=changes[0].value;
        assert.equal(amount.currency_code,'EUR');
        assert.equal(amount.breakdown.item_total.value,product.toFixed(2));
        assert.equal(+amount.value,+(product+ +amount.breakdown.shipping.value).toFixed(2));
        return Promise.resolve();
    }}};
    for(const [country,shipping] of [['DE','6.90'],['FR','20.95'],[' de ','6.90'],['AT','20.95'],['DE','6.90']]){
        await options.onShippingChange({shipping_address:{country_code:country}},actions);
        let order;
        options.createOrder({}, {order:{create:value=>{order=value;return Promise.resolve('test-only');}}});
        assert.equal(order.purchase_units[0].amount.breakdown.shipping.value,shipping);
        assert.equal(order.purchase_units[0].amount.value,(product+ +shipping).toFixed(2));
        assert.equal(order.application_context.shipping_preference,'GET_FROM_FILE');
    }
    assert.equal(patches,5);
    assert.equal(rejections,0,'DE and EU must be accepted');
    for(const data of [{shipping_address:{country_code:'US'}},{shipping_address:{country_code:'GB'}},{shipping_address:{country_code:'CH'}},{},null]){
        await options.onShippingChange(data,actions);
    }
    assert.equal(rejections,5);
    assert.equal(patches,5,'unsupported/missing countries must not update the order');
    const failure=new Error('simulated PayPal patch failure');
    await assert.rejects(options.onShippingChange({shipping_address:{country_code:'DE'}},{order:{patch:()=>Promise.reject(failure)}}),error=>error===failure);
}
console.log('PASS: both products accept DE/EU, update matching shipping totals, reject unsupported/missing countries and propagate patch failures.');
