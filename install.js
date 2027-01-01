const commands = [...document.querySelectorAll('[data-name]')];
const choices = document.querySelector('#choices');
const copy = document.querySelector('#copy');
const label = copy.querySelector('span');
let selected, timer;

function select(command) {
  selected = command;
  commands.forEach((item, index) => {
    item.hidden = item !== command;
    choices.children[index].setAttribute('aria-pressed', item === command);
  });
  document.querySelector('#note').hidden = command.dataset.name !== 'RHEL / Fedora';
  label.textContent = 'Copy';
}

for (const command of commands) {
  const button = document.createElement('button');
  button.textContent = command.dataset.name;
  button.onclick = () => select(command);
  choices.append(button);
}
select(commands[0]);
copy.hidden = false;
copy.onclick = async () => {
  const code = selected.querySelector('code');
  try {
    await navigator.clipboard.writeText(code.textContent);
    label.textContent = 'Copied';
  } catch {
    window.getSelection().selectAllChildren(code);
    label.textContent = 'Select & copy';
  }
  clearTimeout(timer);
  timer = setTimeout(() => label.textContent = 'Copy', 2200);
};
