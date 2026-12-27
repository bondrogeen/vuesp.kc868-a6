export const findDuplicateIds = (items: ReadonlyArray<{ id: string }>): string[] => {
  const seen = new Set<string>();
  const duplicates = new Set<string>();

  for (const { id } of items) {
    if (seen.has(id)) duplicates.add(id);
    else seen.add(id);
  }

  return [...duplicates];
};
