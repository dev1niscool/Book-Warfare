// Only the host advances these rules. All clients render the same state.
export const MAX_LOAD_MS = 60_000;
export function playerName(value) {
  const name = typeof value === 'string' ? value.trim().slice(0, 28) : '';
  return name || 'Visiting book';
}

export class HostLobby {
  constructor(name, mode, field) {
    this.nextPlayer = 1;
    this.deadline = 0;
    this.state = {
      mode: mode === 'team' ? 'team' : 'duel',
      field,
      phase: 'lobby',
      round: 0,
      revision: 0,
      countdown: 0,
      players: [],
      result: null,
      notice: '',
    };
    this.state.players.push(this.player('host', name, 0));
  }

  player(id, name, slot) {
    return {
      id,
      name: playerName(name),
      slot,
      team: slot % 2 ? 'quad' : 'river',
      ready: false,
      loaded: false,
    };
  }

  admit(name) {
    const { mode, phase, players } = this.state;
    if (players.length >= (mode === 'team' ? 6 : 2)) throw new Error('This room is full.');
    if (phase !== 'lobby' && phase !== 'countdown') throw new Error('This round is already underway.');
    if (phase === 'countdown') this.reset('A new player joined. Ready up to start.');
    let slot = 0;
    while (players.some((player) => player.slot === slot)) slot++;
    const player = this.player('p' + this.nextPlayer++, name, slot);
    players.push(player);
    players.sort((a, b) => a.slot - b.slot);
    return player.id;
  }

  reset(notice = '') {
    Object.assign(this.state, { phase: 'lobby', countdown: 0, result: null, notice });
    this.state.revision++;
    this.deadline = 0;
    for (const player of this.state.players) Object.assign(player, { ready: false, loaded: false });
    return true;
  }

  depart(id) {
    const players = this.state.players;
    const index = players.findIndex((player) => player.id === id);
    if (index < 1) return false;
    const [player] = players.splice(index, 1);
    return this.reset(player.name + ' left the room.');
  }

  setField(field) {
    if (!['lobby', 'countdown'].includes(this.state.phase) || this.state.field === field) return false;
    if (!(typeof field === 'string' && field.length > 0 && field.length <= 100) && !Number.isInteger(field))
      return false;
    this.state.field = field;
    return this.reset('Field changed. Ready up to start.');
  }

  ready(id, value, now) {
    const state = this.state;
    if (!['lobby', 'countdown'].includes(state.phase) || typeof value !== 'boolean') return false;
    const player = state.players.find((player) => player.id === id);
    if (!player || player.ready === value) return false;
    player.ready = value;
    state.notice = '';
    if (
      state.players.every((player) => player.ready) &&
      (state.mode === 'team' || state.players.length === 2)
    ) {
      state.phase = 'countdown';
      state.countdown = 3;
      this.deadline = now + 3000;
    } else {
      state.phase = 'lobby';
      state.countdown = 0;
      this.deadline = 0;
    }
    return true;
  }

  tick(now) {
    const state = this.state;
    if (state.phase === 'loading' && now >= this.deadline)
      return this.reset('Campus loading timed out. Ready up to try again.');
    if (state.phase !== 'countdown') return false;
    const seconds = Math.max(0, Math.ceil((this.deadline - now) / 1000));
    if (seconds === state.countdown) return false;
    state.countdown = seconds;
    if (!seconds) {
      state.phase = 'loading';
      state.round++;
      this.deadline = now + MAX_LOAD_MS;
    }
    return true;
  }

  loaded(id, round) {
    const state = this.state,
      player = state.players.find((player) => player.id === id);
    if (state.phase !== 'loading' || state.round !== round || !player || player.loaded) return false;
    player.loaded = true;
    if (state.players.every((player) => player.loaded)) {
      state.phase = 'playing';
      this.deadline = 0;
    }
    return true;
  }

  finish(result) {
    if (this.state.phase !== 'playing') return false;
    Object.assign(this.state, { phase: 'results', result });
    return true;
  }
}
