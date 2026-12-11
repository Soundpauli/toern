// Keep the drawer, accessibility state and chevron in sync with part selection.
const toggle=document.getElementById('inspector-toggle');
const inspector=document.getElementById('inspector');
if(toggle&&inspector){
 function setOpen(open){
  document.body.classList.toggle('inspector-open',open);
  toggle.setAttribute('aria-expanded',String(open));
  toggle.setAttribute('aria-label',open?'Close component details':'Open component details');
  inspector.setAttribute('aria-hidden',String(!open));
  inspector.inert=!open;
  if(!open&&inspector.contains(document.activeElement))toggle.focus();
 }
 document.addEventListener('board-explorer:part-selected',()=>setOpen(true));
 document.addEventListener('board-explorer:inspector-closed',()=>setOpen(false));
 toggle.addEventListener('click',()=>setOpen(toggle.getAttribute('aria-expanded')!=='true'));
 document.addEventListener('keydown',event=>{
  if(event.key==='Escape'&&toggle.getAttribute('aria-expanded')==='true'){
   setOpen(false);toggle.focus();
  }
 });
 setOpen(false);
}
