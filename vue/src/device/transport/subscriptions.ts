/** Small listener registry shared by transports and the device client. */
export class SubscriptionSet<TArgs extends unknown[]> {
  private readonly handlers = new Set<(...args: TArgs) => void>();

  add(handler: (...args: TArgs) => void): () => void {
    this.handlers.add(handler);
    return () => {
      this.handlers.delete(handler);
    };
  }

  emit(...args: TArgs): void {
    for (const handler of [...this.handlers]) handler(...args);
  }
}
