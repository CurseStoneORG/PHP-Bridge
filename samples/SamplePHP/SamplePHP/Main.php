<?php
declare(strict_types=1);

namespace SamplePHP;

use cs\event\BlockBreakEvent;
use cs\event\PlayerJoinEvent;
use cs\Plugin;

/* Sample PHP plugin: exercises listeners, a command, a task and the
 * config facade. It is also the smoke-test payload of the CI build. */
final class Main extends Plugin {
    public function onEnable(): bool {
        $logger = $this->getLogger();
        $logger->info('sample plugin enabled from ' . ($this->getConfig()->get('source', 'folder')));

        $this->listen('PlayerJoinEvent', function (PlayerJoinEvent $event) use ($logger): void {
            $logger->info('welcome ' . $event->player->getName());
        });

        $this->listen('BlockBreakEvent', function (BlockBreakEvent $event) use ($logger): void {
            if ($event->blockId === 7) { // bedrock
                $event->cancel();
            }
        });

        $this->registerCommand('phpsample', function ($sender, string $label, array $args): bool {
            $sender->sendMessage('phpsample works, args: ' . implode(',', $args));
            return true;
        }, 'smoke test command');

        // The delayed task doubles as the smoke test's command path: it
        // dispatches /phpsample as the console one second after boot.
        $this->scheduleDelayedTask(function () use ($logger): void {
            $logger->info('delayed task ran');
            $this->getServer()->dispatchCommand('phpsample smoke');
        }, 20);

        return true;
    }

    public function onDisable(): void {
        $this->getLogger()->info('sample plugin disabled');
    }
}
