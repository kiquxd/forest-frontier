"""Fit a small Qwen3 adapter on authored game advice, never on player logs."""
import argparse
import random
from pathlib import Path

import torch
from peft import LoraConfig, get_peft_model
from transformers import AutoModelForCausalLM, AutoTokenizer

MODEL = "Qwen/Qwen3-1.7B"
REVISION = "70d244cc86ccca08cf5af4e1e306ecf908b1ad5e"
EXAMPLES = [
    ("Seamanship: Catch 3 fish, 0 / 3. Fishing learned.",
     "How can we explore water?", "Catch three fish, then learn Seamanship in Knowledge. We will also need a shipwright at the local shipyard."),
    ("Gathering: free lesson. Fishing needs Gathering and 10 gathered sites.",
     "What stops us sailing?", "Start with the free Gathering lesson in Knowledge. Gather from ten sites to unlock Fishing."),
    ("Fishing learned. Seamanship: Catch 3 fish, 2 / 3.",
     "What is blocking us on the water?", "We need one more fish. Then learn Seamanship in Knowledge."),
    ("Pier needs 20 wood and 8 stone. Wood 19, stone 8.",
     "Can we build the pier?", "We are one wood short. Deliver it to the town warehouse, then choose Build pier."),
    ("No open coast within 3900 of the depot.",
     "Why can't we sail from here?", "Our depot has no open coast within reach. We need a coastal town for the pier."),
    ("Seamanship learned. Need a shipwright at the local yard.",
     "How do we explore the sea?", "Have a qualified shipwright report to our shipyard. Then check Build pier in Fleet."),
    ("Food 3, demand 5, free_workers 0. Meals precede harvest.",
     "Why are we hungry?", "We have three meals for five people. Stop personal orders to free local workers and approve a Food plan for the next harvest."),
    ("Food 8, demand 4, keep_orders true. Keep orders skips municipal production.",
     "Why is food falling?", "We have two turns of food. Reopen the town plan and choose Food instead of Keep orders."),
    ("Food 36, demand 4, reeds 0. Municipal shortages cost two morale.",
     "Why did morale fall?", "We have enough food but no reeds. Choose Reeds in the town plan."),
    ("Food 0, demand 4. Hunger costs ten morale.",
     "Why is morale low?", "Our warehouse is out of food. Deliver berries or fish and free workers for the Food plan."),
    ("Construction: Craft 4 items, 3 / 4. Tools learned.",
     "Can I expand?", "Craft one more item, then learn Construction in Knowledge."),
    ("No local survey available.", "Where is the closest ore?",
     "I don't know of a surveyed deposit here. Check the discovery archive."),
]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(exist_ok=False, parents=True)
    random.seed(42)
    torch.manual_seed(42)
    device = "mps" if torch.backends.mps.is_available() else "cpu"
    tokenizer = AutoTokenizer.from_pretrained(MODEL, revision=REVISION)
    base = AutoModelForCausalLM.from_pretrained(
        MODEL, revision=REVISION, dtype=torch.bfloat16, attn_implementation="eager"
    ).to(device)
    config = LoraConfig(r=8, lora_alpha=16, target_modules=["q_proj", "v_proj"],
                        layers_to_transform=list(range(base.config.num_hidden_layers - 8,
                                                       base.config.num_hidden_layers)),
                        task_type="CAUSAL_LM")
    model = get_peft_model(base, config)
    model.train()
    optimizer = torch.optim.AdamW([p for p in model.parameters() if p.requires_grad],
                                  lr=0.00015)
    for epoch in range(2):
        losses = []
        random.shuffle(EXAMPLES)
        for facts, question, answer in EXAMPLES:
            messages = [
                {"role": "system", "content": "You are a resident in Forest Frontier. Give one concrete next step. Game context: " + facts},
                {"role": "user", "content": question},
            ]
            prompt = tokenizer.apply_chat_template(messages, add_generation_prompt=True,
                                                   enable_thinking=False)
            tokens = prompt + tokenizer.encode(answer, add_special_tokens=False) + [tokenizer.eos_token_id]
            inputs = torch.tensor([tokens], device=device)
            labels = inputs.clone()
            labels[:, :len(prompt)] = -100
            optimizer.zero_grad()
            loss = model(input_ids=inputs, labels=labels, use_cache=False).loss
            if not torch.isfinite(loss):
                raise ValueError("Non-finite training loss")
            loss.backward()
            torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
            optimizer.step()
            losses.append(loss.item())
        print(f"epoch {epoch + 1}: training loss {sum(losses)/len(losses):.4f}", flush=True)
    model.save_pretrained(args.output)


if __name__ == "__main__":
    main()
