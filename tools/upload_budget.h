/* The reader publishes the complete HD01 byte count with rd. Limit how
   much we admit before locking or advancing the next ticket. A single
   oversized request gets its own frame, so the queue always progresses.
   Do not skip ahead: an unconsumed entry remains owned by the queue. */
static int stDefer(DWORD sent, DWORD next) {
    const DWORD limit=8u<<20;
    return sent && next && (sent>=limit || next>limit-sent);
}
